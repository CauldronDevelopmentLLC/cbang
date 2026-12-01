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

#include <cstring>

#include <bzlib.h>


namespace cb {
  class BZip2Decompressor {
    static const unsigned BUFFER_SIZE = 4096;

    class BZip2DecompressorImpl {
      bz_stream bz;
      char buffer[BUFFER_SIZE];
      bool open    = false;
      bool started = false; // Some input seen
      bool ended   = false; // At the end of a stream
      bool eof     = false; // At the end of the source

    public:
      BZip2DecompressorImpl() {init();}
      ~BZip2DecompressorImpl() {release();}


      static const char *errorString(int code) {
        switch (code) {
        case BZ_DATA_ERROR:       return "corrupt data";
        case BZ_DATA_ERROR_MAGIC: return "not bzip2 data";
        case BZ_MEM_ERROR:        return "out of memory";
        default:                  return "unexpected error";
        }
      }


      void init() {
        memset(&bz, 0, sizeof(bz_stream));
        int ret = BZ2_bzDecompressInit(&bz, 0, 0);
        if (ret != BZ_OK)
          CBANG_THROW("bzip2 decompression init failed: " << errorString(ret));
        open = true;
        ended = false;
      }


      // Another stream may follow the last, as bzip2 writes them
      void restart() {
        bz_stream last = bz;

        release();
        init();

        bz.next_in   = last.next_in;
        bz.avail_in  = last.avail_in;
        bz.next_out  = last.next_out;
        bz.avail_out = last.avail_out;
      }


      void decompress() {
        int ret = BZ2_bzDecompress(&bz);

        if (ret == BZ_STREAM_END) ended = true;
        else if (ret != BZ_OK)
          CBANG_THROW("bzip2 decompression failed: " << errorString(ret));
      }


      template<typename Source>
      std::streamsize read(Source &src, char *s, std::streamsize n) {
        if (!n) return 0;

        bz.next_out = s;
        bz.avail_out = n;

        while (bz.avail_out) {
          if (!bz.avail_in && !eof) {
            std::streamsize count = io::read(src, buffer, BUFFER_SIZE);

            if (count < 0) eof = true;
            else if (!count) break; // Nothing available yet
            else {
              bz.next_in = buffer;
              bz.avail_in = count;
              started = true;
            }
          }

          if (!bz.avail_in) {
            // Empty input is empty, input ending inside a stream is not
            if (started && !ended) CBANG_THROW("Truncated bzip2 data");
            break;
          }

          if (ended) restart();
          decompress();
        }

        std::streamsize count = n - bz.avail_out;
        return count || !eof ? count : -1;
      }


      template<typename Sink>
      std::streamsize write(Sink &dest, const char *s, std::streamsize n) {
        bz.next_in = (char *)s;
        bz.avail_in = n;

        while (bz.avail_in) {
          if (ended) restart();

          bz.next_out = buffer;
          bz.avail_out = BUFFER_SIZE;

          decompress();
          io::write(dest, buffer, BUFFER_SIZE - bz.avail_out);
        }

        return n;
      }


      template<typename Sink> void close(Sink &dest, BOOST_IOS::openmode m) {
        if (!open || !(m & BOOST_IOS::out) || ended) return;

        // Flush what bzlib still holds.  Truncated data is not detected here
        // because close() may be called from a destructor.
        int ret;
        do {
          bz.next_in = 0;
          bz.avail_in = 0;
          bz.next_out = buffer;
          bz.avail_out = BUFFER_SIZE;

          ret = BZ2_bzDecompress(&bz);
          io::write(dest, buffer, BUFFER_SIZE - bz.avail_out);
        } while (ret == BZ_OK && bz.avail_out != BUFFER_SIZE);
      }


      void release() {
        if (!open) return;
        BZ2_bzDecompressEnd(&bz);
        open = false;
      }
    };

    SmartPointer<BZip2DecompressorImpl> impl;


  public:
    typedef char char_type;
    struct category :
      io::dual_use, io::filter_tag, io::multichar_tag, io::closable_tag {};


    BZip2Decompressor() : impl(new BZip2DecompressorImpl) {}


    template<typename Source>
    std::streamsize read(Source &src, char *s, std::streamsize n) {
      return impl->read(src, s, n);
    }


    template<typename Sink>
    std::streamsize write(Sink &dest, const char *s, std::streamsize n) {
      return impl->write(dest, s, n);
    }


    template<typename Sink> void close(Sink &dest, BOOST_IOS::openmode m) {
      impl->close(dest, m);
    }
  };
}
