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
  class ZstdCompressor {
    class ZstdCompressorImpl {
      ZSTD_CCtx *ctx;
      std::vector<char> buffer;
      ZSTD_inBuffer in = {0, 0, 0}; // Only used by read()
      bool eof = false;             // At the end of the source
      bool done = false;            // The frame ended

    public:
      ZstdCompressorImpl(int level) :
        ctx(ZSTD_createCCtx()), buffer(ZSTD_CStreamOutSize()) {
        if (!ctx) CBANG_THROW("Failed to create Zstd compression context");

        // A content checksum lets decompression detect corrupt data
        ZSTD_CCtx_setParameter(ctx, ZSTD_c_compressionLevel, level);
        ZSTD_CCtx_setParameter(ctx, ZSTD_c_checksumFlag, 1);
      }


      ~ZstdCompressorImpl() {ZSTD_freeCCtx(ctx);}


      // Returns 0 when the frame is complete, if ending it
      size_t compress(ZSTD_outBuffer &out, ZSTD_inBuffer &in, bool end) {
        ZSTD_EndDirective op = end ? ZSTD_e_end : ZSTD_e_continue;
        size_t ret = ZSTD_compressStream2(ctx, &out, &in, op);
        if (ZSTD_isError(ret))
          CBANG_THROW("Zstd compression failed: " << ZSTD_getErrorName(ret));
        return ret;
      }


      template<typename Source>
      std::streamsize read(Source &src, char *s, std::streamsize n) {
        ZSTD_outBuffer out = {s, (size_t)n, 0};

        while (!done && out.pos < out.size) {
          if (in.pos == in.size && !eof) {
            std::streamsize count =
              io::read(src, buffer.data(), buffer.size());
            if (!count) break; // Nothing available yet
            if (count < 0) eof = true;
            in = {buffer.data(), eof ? 0 : (size_t)count, 0};
          }

          if (!compress(out, in, eof) && eof) done = true;
        }

        return out.pos || !n || !done ? out.pos : -1;
      }


      template<typename Sink>
      void write(Sink &dest, const char *s, size_t n, bool end) {
        ZSTD_inBuffer in = {s, n, 0};
        size_t ret;

        do {
          ZSTD_outBuffer out = {buffer.data(), buffer.size(), 0};
          ret = compress(out, in, end);
          if (io::write(dest, buffer.data(), out.pos) !=
              (std::streamsize)out.pos)
            CBANG_THROW("Failed to write Zstd compressed data");
        } while (end ? ret : in.pos < in.size);
      }
    };


    SmartPointer<ZstdCompressorImpl> impl;

  public:
    typedef char char_type;
    struct category :
      io::dual_use, io::filter_tag, io::multichar_tag, io::closable_tag {};


    // Higher levels are slower and on mostly numeric text often no smaller
    ZstdCompressor(int level = 1) : impl(new ZstdCompressorImpl(level)) {}


    template<typename Source>
    std::streamsize read(Source &src, char *s, std::streamsize n) {
      return impl->read(src, s, n);
    }


    template<typename Sink>
    std::streamsize write(Sink &dest, const char *s, std::streamsize n) {
      impl->write(dest, s, n, false);
      return n;
    }


    template<typename Sink> void close(Sink &dest, BOOST_IOS::openmode m) {
      if (m & BOOST_IOS::out) impl->write(dest, 0, 0, true);
    }
  };
}
