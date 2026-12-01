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

#include <cbang/String.h>
#include <cbang/Errors.h>
#include <cbang/Catch.h>

#include <iostream>
#include <sstream>
#include <iomanip>
#include <limits>
#include <vector>
#include <cinttypes>
#include <clocale>

using namespace cb;
using namespace std;


namespace {
  const char *statusName(String::StrictResult r) {
    switch (r) {
    case String::STRICT_OK:      return "OK";
    case String::STRICT_INVALID: return "INVALID";
    case String::STRICT_RANGE:   return "RANGE";
    }
    return "?";
  }


  // Not printf(), it depends on the C locale
  template <typename T> string formatFP(T x) {
    ostringstream str;
    str << setprecision(numeric_limits<T>::max_digits10) << x;
    return str.str();
  }


  string format(double x)   {return formatFP(x);}
  string format(float x)    {return formatFP(x);}
  string format(int64_t x)  {return String::printf("%" PRId64, x);}
  string format(uint64_t x) {return String::printf("%" PRIu64, x);}
  string format(int32_t x)  {return format((int64_t)x);}
  string format(uint32_t x) {return format((uint64_t)x);}
  string format(int16_t x)  {return format((int64_t)x);}
  string format(uint16_t x) {return format((uint64_t)x);}
  string format(int8_t x)   {return format((int64_t)x);}
  string format(uint8_t x)  {return format((uint64_t)x);}


  template <typename T>
  void test(const string &s, const vector<string> &range) {
    bool hasRange = range.size() == 2;
    T min = 0, max = 0;
    if (hasRange) {
      min = String::parseStrict<T>(range[0]);
      max = String::parseStrict<T>(range[1]);
    }

    T value = 0;
    String::StrictResult r = hasRange ?
      String::parseStrict(s, value, min, max) : String::parseStrict(s, value);

    cout << statusName(r);
    if (r == String::STRICT_OK) cout << ' ' << format(value);

    // The throwing variant must agree
    try {
      T x = hasRange ? String::parseStrict<T>(s, min, max) :
        String::parseStrict<T>(s);
      if (r != String::STRICT_OK || format(x) != format(value))
        cout << " MISMATCH " << format(x);

    } catch (const ParseError &e) {
      if (e.getCode() != r) cout << " MISMATCH code " << e.getCode();
      cout << " (" << e.getMessage() << ")";
    }

    cout << endl;
  }
}


// Each line: <type> <C escaped string, '' if empty> [<min> <max>]
int main(int argc, char *argv[]) {
  try {
    // Parsing must not depend on the locale.  Output must not change if the
    // locale is not installed.
    if (1 < argc) setlocale(LC_ALL, argv[1]);

    string line;
    while (getline(cin, line)) {
      if (line.empty() || line[0] == '#') continue;

      vector<string> args;
      String::tokenize(line, args, " ");
      if (args.size() != 2 && args.size() != 4)
        THROW("Invalid test line: " << line);

      string type = args[0];
      string s = args[1] == "''" ? "" : String::unescapeC(args[1]);
      vector<string> range(args.begin() + 2, args.end());

      cout << line << " -> ";

      if (type == "utf8") {
        size_t i = String::findInvalidUTF8(s);
        if (i == string::npos) cout << "OK\n";
        else cout << "INVALID at " << i << "\n";
        continue;
      }

      if      (type == "double") test<double>(s, range);
      else if (type == "float")  test<float>(s, range);
      else if (type == "s8")     test<int8_t>(s, range);
      else if (type == "u8")     test<uint8_t>(s, range);
      else if (type == "s16")    test<int16_t>(s, range);
      else if (type == "u16")    test<uint16_t>(s, range);
      else if (type == "s32")    test<int32_t>(s, range);
      else if (type == "u32")    test<uint32_t>(s, range);
      else if (type == "s64")    test<int64_t>(s, range);
      else if (type == "u64")    test<uint64_t>(s, range);
      else THROW("Unknown type " << type);
    }

    return 0;

  } CATCH_ERROR;

  return 1;
}
