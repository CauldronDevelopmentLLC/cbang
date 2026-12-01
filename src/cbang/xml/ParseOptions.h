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

#include <cstdint>


namespace cb {
  namespace XML {
    /**
     * What an XML parse accepts.  The defaults accept everything, as XML
     * reading always has.  For untrusted input disallow what is not needed
     * and set limits.
     *
     * Errors caused by these options throw an Exception with the code
     * POLICY_ERROR or LIMIT_ERROR and the position in the document as its
     * location.  Syntax and handler errors keep code 0.
     */
    struct ParseOptions {
      enum {
        POLICY_ERROR = 1, ///< Something disallowed below
        LIMIT_ERROR  = 2, ///< A limit exceeded
      };

      /// Process <include file="..."/>, Reader only.  When false <include>
      /// is an ordinary element and no file is read.
      bool allowIncludes = true;

      /// DOCTYPE, which also declares entities
      bool allowDoctype = true;

      /// Processing instructions.  The <?xml ...?> declaration is not one.
      bool allowPIs = true;

      bool allowComments = true;
      bool allowCDATA = true;

      /// Character references, e.g. &#65;.  This and the next two are
      /// checked in the raw input of text and start tags.  They do not check
      /// the replacement text of entities declared in a DOCTYPE.
      bool allowCharRefs = true;

      /// Entity references, the predefined, e.g. &lt;, and declared ones
      bool allowEntityRefs = true;

      /// Raw tab, CR and LF in attribute values, which XML parsers replace
      /// with spaces.  Character references to them are not raw.
      bool allowAttrControls = true;

      /// Only printable ASCII, tab, CR and LF in the raw input and, if
      /// character references are allowed, in decoded attribute values and
      /// text.  This also rejects byte order marks and multibyte encodings.
      bool asciiOnly = false;

      // Limits, zero is unlimited
      uint64_t maxInputSize   = 0; ///< Bytes
      unsigned maxDepth       = 0; ///< Element nesting, the root is 1
      uint64_t maxElements    = 0;
      unsigned maxAttributes  = 0; ///< Per element
      unsigned maxNameLength  = 0; ///< Element and attribute names, bytes
      uint64_t maxValueLength = 0; ///< Attribute values, decoded, bytes
      uint64_t maxTextLength  = 0; ///< Text directly in an element, decoded

      /// True if a reference or attribute check needs the raw input
      bool checkRaw() const
      {return !allowCharRefs || !allowEntityRefs || !allowAttrControls;}
    };
  }
}
