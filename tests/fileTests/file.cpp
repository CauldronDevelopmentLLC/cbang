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

#include <cbang/Exception.h>
#include <cbang/Errors.h>
#include <cbang/String.h>
#include <cbang/os/SystemUtilities.h>
#include <cbang/Catch.h>

#include <iostream>

#include <sys/stat.h>

using namespace cb;
using namespace std;
using namespace cb::SystemUtilities;


namespace {
  const char *typeName(FileType type) {
    switch (type) {
    case FILE_TYPE_NONE:      return "none";
    case FILE_TYPE_REGULAR:   return "regular";
    case FILE_TYPE_DIRECTORY: return "directory";
    case FILE_TYPE_SYMLINK:   return "symlink";
    case FILE_TYPE_OTHER:     return "other";
    }

    return "invalid";
  }


  unsigned parseFlags(const string &s) {
    unsigned flags = 0;
    vector<string> names;
    String::tokenize(s, names, ",");

    for (auto &name : names)
      if (name == "regular") flags |= READ_REGULAR_ONLY;
      else if (name == "nofollow") flags |= READ_NO_FOLLOW;
      else if (name != "none") THROW("Invalid flag '" << name << "'");

    return flags;
  }


  void usage(const char *name) {
    cout
      << "Usage: " << name << " [COMMANDS]\n\n"
      << "COMMANDS:\n"
      << "\t--write <path> <text>        Write a file\n"
      << "\t--mkdir <path>               Create a directory\n"
      << "\t--symlink <target> <path>    Create a symbolic link\n"
      << "\t--mkfifo <path>              Create a FIFO\n"
      << "\t--unlink <path>              Remove a file or link\n"
      << "\t--read <path> <max> <flags>  readFile(), flags none, regular,\n"
      << "\t                             nofollow or regular,nofollow\n"
      << "\t--list <dir>                 listDirectoryEntries()\n"
      << "\t--wildcard <s> <pattern>     String::wildcardMatch()\n"
      << "\t--core-limit <soft>          Set and print the core size limit\n"
      << endl;
  }
}


int main(int argc, char *argv[]) {
  try {
    for (int i = 1; i < argc; i++) {
      string arg = argv[i];
      auto next = [&] () -> string {
        if (argc <= i + 1) THROW("Missing argument to " << arg);
        return argv[++i];
      };

      if (arg == "--help") {
        usage(argv[0]);
        return 0;
      }

      try {
        if (arg == "--write") {
          string path = next();
          *oopen(path) << next();

        } else if (arg == "--mkdir") mkdir(next());
        else if (arg == "--symlink") {
          string target = next();
          symlink(target, next());

        } else if (arg == "--mkfifo") {
          string path = next();
          if (mkfifo(path.c_str(), 0600)) THROW("mkfifo failed");

        } else if (arg == "--unlink") unlink(next());
        else if (arg == "--read") {
          string path = next();
          uint64_t max = String::parseU64(next());
          unsigned flags = parseFlags(next());
          string data = readFile(path, max, flags);
          cout << "read " << path << ": " << data.size() << " '" << data
               << "'" << endl;

        } else if (arg == "--list") {
          string dir = next();
          auto entries = listDirectoryEntries(dir);
          cout << "list " << dir << ":";
          for (auto &e : entries)
            cout << " " << e.name << "=" << typeName(e.type);
          cout << endl;

        } else if (arg == "--wildcard") {
          string s = next();
          string pattern = next();
          cout << "wildcard '" << s << "' '" << pattern << "': "
               << String(String::wildcardMatch(s, pattern)) << endl;

        } else if (arg == "--core-limit") {
          ResourceLimit limit = getResourceLimit(RESOURCE_CORE_SIZE);
          limit.soft = String::parseU64(next());
          setResourceLimit(RESOURCE_CORE_SIZE, limit);
          cout << "core-limit: "
               << getResourceLimit(RESOURCE_CORE_SIZE).soft << endl;

        } else {
          usage(argv[0]);
          THROW("Invalid arg '" << arg << "'");
        }

      } catch (const LimitError &e) {
        cout << arg << " LimitError: " << e.getMessage() << endl;

      } catch (const Exception &e) {
        cout << arg << " Error: " << e.getMessage() << endl;
      }
    }

    return 0;

  } CATCH_ERROR;

  return 1;
}
