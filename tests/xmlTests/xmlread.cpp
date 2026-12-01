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

// Reads an XML file with XML::Reader and prints its elements, or the error.
// Usage: xmlread <file> [option ...], see the options below.

#include <cbang/xml/Reader.h>
#include <cbang/xml/Handler.h>
#include <cbang/String.h>

#include <iostream>

using namespace cb;
using namespace std;


namespace {
  string escape(const string &s) {
    string r;

    for (char c: s)
      switch (c) {
      case '\t': r += "\\t"; break;
      case '\n': r += "\\n"; break;
      case '\r': r += "\\r"; break;
      default:
        if (c < 0x20 || 0x7e < c)
          r += String::printf("\\x%02x", (unsigned char)c);
        else r += c;
      }

    return r;
  }


  class Printer : public XML::Handler {
    unsigned depth = 0;
    string buffer;

    void flush() {
      if (!String::trim(buffer).empty())
        cout << string(depth * 2, ' ') << "text '" << escape(buffer) << "'\n";
      buffer.clear();
    }

  public:
    // From XML::Handler
    void startElement(const string &name,
                      const XML::Attributes &attrs) override {
      flush();
      cout << string(depth++ * 2, ' ') << name;
      for (auto &attr: attrs)
        cout << ' ' << attr.first << "='" << escape(attr.second) << "'";
      cout << '\n';
    }


    void endElement(const string &name) override {flush(); depth--;}
    void text(const string &text) override {buffer += text;}
  };
}


int main(int argc, char *argv[]) {
  if (argc < 2) {
    cerr << "Usage: " << argv[0] << " <file> [option ...]\n";
    return 2;
  }

  XML::ParseOptions o;

  for (int i = 2; i < argc; i++) {
    string arg = argv[i];
    string name = arg.substr(0, arg.find('='));
    uint64_t value = name == arg ? 0 : String::parseU64(arg.substr(
                                                          name.size() + 1));

    if (name == "strict")
      o.allowIncludes = o.allowDoctype = o.allowPIs = o.allowComments =
        o.allowCDATA = false;
    else if (name == "no-includes")     o.allowIncludes     = false;
    else if (name == "no-doctype")      o.allowDoctype      = false;
    else if (name == "no-pis")          o.allowPIs          = false;
    else if (name == "no-comments")     o.allowComments     = false;
    else if (name == "no-cdata")        o.allowCDATA        = false;
    else if (name == "no-char-refs")    o.allowCharRefs     = false;
    else if (name == "no-entity-refs")  o.allowEntityRefs   = false;
    else if (name == "no-attr-controls") o.allowAttrControls = false;
    else if (name == "ascii")           o.asciiOnly         = true;
    else if (name == "max-input")       o.maxInputSize      = value;
    else if (name == "max-depth")       o.maxDepth          = value;
    else if (name == "max-elements")    o.maxElements       = value;
    else if (name == "max-attributes")  o.maxAttributes     = value;
    else if (name == "max-name")        o.maxNameLength     = value;
    else if (name == "max-value")       o.maxValueLength    = value;
    else if (name == "max-text")        o.maxTextLength     = value;
    else {cerr << "Unknown option " << arg << '\n'; return 2;}
  }

  try {
    XML::Reader reader(false);
    reader.setOptions(o);

    Printer printer;
    reader.read(argv[1], &printer);
    return 0;

  } catch (const Exception &e) {
    const FileLocation &loc = e.getLocation();
    cout << "error " << e.getCode() << " at " << loc.getLine() << ':'
         << loc.getCol() << ": " << e.getMessage() << '\n';
    return 1;
  }
}
