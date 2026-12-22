/******************************************************************************\

          This file is part of the C! library.  A.K.A the cbang library.

                Copyright (c) 2021-2026, Cauldron Development  Oy
                Copyright (c) 2003-2021, Cauldron Development LLC
                               All rights reserved.

         The C! library is free software: you can redistribute it and/or
        modify it under the terms of the GNU Lesser General Public License
       as published by the Free Software Foundation, either version 2.1 of
               the License, or (at your option) any later version.

        The C! library is distributed in the hope that it will be useful,
          but WITHOUT ANY WARRANTY; without even the implied warranty of
        MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
                 Lesser General Public License for more details.

         You should have received a copy of the GNU Lesser General Public
                 License along with the C! library.  If not, see
                         <http://www.gnu.org/licenses/>.

        In addition, BSD licensing may be granted on a case by case basis
        by written permission from at least one of the copyright holders.
           You may request written permission by emailing the authors.

                  For information regarding this software email:
                                 Joseph Coffland
                          joseph@cauldrondevelopment.com

\******************************************************************************/

#pragma once

#include <cbang/SmartPointer.h>
#include <cbang/Exception.h>
#include <cbang/boost/IOStreams.h>

#include <vector>

#include <zstd.h>


namespace cb {
  class ZstdDecompressor {
    class ZstdDecompressorImpl {
      ZSTD_DCtx *ctx;
      std::vector<char> buffer;
      ZSTD_inBuffer in = {0, 0, 0}; // Only used by read()
      bool eof = false;             // At the end of the source
      bool frameDone = true;        // Not inside a frame

    public:
      ZstdDecompressorImpl() :
        ctx(ZSTD_createDCtx()), buffer(ZSTD_DStreamOutSize()) {
        if (!ctx) CBANG_THROW("Failed to create Zstd decompression context");
      }


      ~ZstdDecompressorImpl() {ZSTD_freeDCtx(ctx);}


      // Returns true if it consumed input or produced output.  Frames may
      // follow each other, as zstd writes them.
      bool decompress(ZSTD_outBuffer &out, ZSTD_inBuffer &in) {
        size_t inPos = in.pos;
        size_t outPos = out.pos;

        size_t ret = ZSTD_decompressStream(ctx, &out, &in);
        if (ZSTD_isError(ret))
          CBANG_THROW("Zstd decompression failed: " << ZSTD_getErrorName(ret));

        if (inPos == in.pos && outPos == out.pos) return false;
        frameDone = !ret;
        return true;
      }


      template<typename Source>
      std::streamsize read(Source &src, char *s, std::streamsize n) {
        ZSTD_outBuffer out = {s, (size_t)n, 0};

        while (out.pos < out.size) {
          if (in.pos == in.size && !eof) {
            std::streamsize count =
              io::read(src, buffer.data(), buffer.size());
            if (!count) break; // Nothing available yet
            if (count < 0) eof = true;
            in = {buffer.data(), eof ? 0 : (size_t)count, 0};
          }

          // With no input at the end to flush what Zstd holds
          if (!decompress(out, in) && eof) {
            if (!frameDone) CBANG_THROW("Truncated Zstd data");
            break;
          }
        }

        return out.pos || !n || !eof ? out.pos : -1;
      }


      template<typename Sink>
      void write(Sink &dest, const char *s, size_t n) {
        ZSTD_inBuffer in = {s, n, 0};
        ZSTD_outBuffer out;

        // A full buffer means Zstd may hold more
        do {
          out = {buffer.data(), buffer.size(), 0};
          decompress(out, in);
          if (io::write(dest, buffer.data(), out.pos) !=
              (std::streamsize)out.pos)
            CBANG_THROW("Failed to write Zstd decompressed data");
        } while (in.pos < in.size || out.pos == out.size);
      }
    };


    SmartPointer<ZstdDecompressorImpl> impl;

  public:
    typedef char char_type;
    struct category :
      io::dual_use, io::filter_tag, io::multichar_tag, io::closable_tag {};


    ZstdDecompressor() : impl(new ZstdDecompressorImpl) {}


    template<typename Source>
    std::streamsize read(Source &src, char *s, std::streamsize n) {
      return impl->read(src, s, n);
    }


    template<typename Sink>
    std::streamsize write(Sink &dest, const char *s, std::streamsize n) {
      impl->write(dest, s, n);
      return n;
    }


    template<typename Sink> void close(Sink &dest, BOOST_IOS::openmode m) {}
  };
}
