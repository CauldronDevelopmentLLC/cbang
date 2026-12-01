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

#include "Processor.h"
#include "ParseOptions.h"

#include <string>
#include <vector>
#include <map>
#include <iostream>


namespace cb {
  namespace XML {
    class HandlerFactory;
    class XIncludeHandler;

    /// Used to read the XML files.  Also handles <include> tags, unless
    /// disabled in the ParseOptions.
    class Reader : public Processor {
      bool skipRoot;
      unsigned depth;
      ParseOptions options;

      struct HandlerRecord;
      std::vector<HandlerRecord> handlers;

      XIncludeHandler *xIncludeHandler;

    public:
      Reader(bool skipRoot = true);
      virtual ~Reader();

      /// Applies to included files too, each counted separately
      void setOptions(const ParseOptions &options);
      const ParseOptions &getOptions() const {return options;}

      void read(const std::string &filename, Handler *handler);
      void read(std::istream &stream, Handler *handler);

      // From Processor
      void pushContext() override;

      // From Handler
      void pushFile(const std::string &filename) override;
      void popFile() override;
      void startElement(
        const std::string &name, const Attributes &attrs) override;
      void endElement(const std::string &name) override;
      void text(const std::string &text) override;
      void cdata(const std::string &data) override;

    protected:
      void push(Handler *handler, HandlerFactory *factory);
      bool pop();
      Handler &get();
    };
  }
}
