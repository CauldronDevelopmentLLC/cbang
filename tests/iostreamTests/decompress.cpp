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

// Decompresses damaged data and reports what a reader sees.  Usage:
//   decompress <bzip2|lz4|zstd|gzip|zlib> <case>
// Cases: valid, empty, truncated, half, corrupt, trailing, concatenated and
// garbage.

#include <cbang/Exception.h>
#include <cbang/comp/CompressionFilter.h>

#include <iostream>
#include <sstream>

using namespace cb;
using namespace std;


static string compress(Compression c, const string &data) {
  ostringstream str;
  {
    io::filtering_ostream out;
    pushCompression(c, out);
    out.push(str);
    out << data;
  }
  return str.str();
}


static string decompress(Compression c, const string &data) {
  istringstream str(data);
  io::filtering_istream in;
  pushDecompression(c, in);
  in.push(str);

  // Rethrow the filter's exception rather than just setting badbit
  in.exceptions(ios::badbit);

  ostringstream out;
  char buffer[1000];
  while (in.read(buffer, sizeof(buffer)) || in.gcount())
    out.write(buffer, in.gcount());

  return out.str();
}


int main(int argc, char *argv[]) {
  if (argc != 3) {
    cerr << "Usage: " << argv[0] << " <compression> <case>" << endl;
    return 1;
  }

  Compression c = Compression::parse(String::toUpper(argv[1]));
  string test = argv[2];

  // Varied enough to take several reads and blocks
  string data;
  for (unsigned i = 0; i < 2000; i++) data += String(i * 7919 % 10007) + ' ';

  string z = compress(c, data);
  string expected = data;

  if (test == "empty") z = expected = "";
  else if (test == "truncated") z.resize(z.size() - 10);
  else if (test == "half") z.resize(z.size() / 2);
  else if (test == "corrupt") z[z.size() / 2] ^= 0x55;
  else if (test == "trailing") z += "junk";
  else if (test == "concatenated") {z += z; expected += data;}
  else if (test == "garbage") z = "this is not compressed data";
  else if (test != "valid") {cerr << "Unknown case " << test << endl; return 1;}

  try {
    string out = decompress(c, z);
    cout << "ok " << out.size() << " bytes, "
         << (out == expected ? "as expected" : "unexpected") << endl;
    return 0;

  } catch (const exception &e) {
    cout << "error: " << e.what() << endl;
    return 1;
  }
}
