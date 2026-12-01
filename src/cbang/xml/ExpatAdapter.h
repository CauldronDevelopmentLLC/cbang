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

#include "Adapter.h"

#include <cbang/SmartPointer.h>
#include <cbang/Exception.h>

#include <string>
#include <vector>


namespace cb {
  namespace XML {
    class ExpatAdapter : public Adapter {
      SmartPointer<Exception> error;
      std::vector<std::string> names;

      void *parser;

      // State for ParseOptions
      uint64_t inputSize = 0;
      uint64_t elements = 0;
      std::vector<uint64_t> textLengths;
      bool inCDATA = false;
      int32_t rawLine = 1;
      uint64_t rawLineStart = 0;

    public:
      ExpatAdapter();
      ~ExpatAdapter();

      // From Adapter
      void read(std::istream &stream) override;

    private:
      void setError(const Exception &e);
      bool hasError() const {return error.get();}

      FileLocation getLocation() const;
      void setFailure(const std::string &msg, int code);
      [[noreturn]] void fail(const std::string &msg, int code);

      void setHandlers();
      void checkInput(const char *data, uint64_t length);
      const char *getEventBytes(uint64_t &length) const;
      void checkReference(const char *s, uint64_t length);
      void checkASCII(const char *s, uint64_t length);
      void checkName(const char *name);
      void checkStart(const char *name, const char **attrs);
      void checkText(const char *text, int len);

      static void start(ExpatAdapter *adapter,
                        const char *name, const char **attrs);
      static void end(ExpatAdapter *adapter, void *data, const char *name);
      static void text(ExpatAdapter *adapter, const char *text, int len);

      static void doctype(void *adapter, const char *name, const char *sysID,
                          const char *pubID, int hasInternalSubset);
      static void pi(void *adapter, const char *target, const char *data);
      static void comment(void *adapter, const char *data);
      static void startCDATA(void *adapter);
      static void endCDATA(void *adapter);
    };
  }
}
