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

#include "ExpatAdapter.h"

#include <expat.h>

#include <cbang/String.h>

#include <cstring>

using namespace std;
using namespace cb;
using namespace cb::XML;

static const int BUFFER_SIZE = 4096;

// Expat 2.9.0 added 64-bit location functions and deprecated the old ones
#if 2 < XML_MAJOR_VERSION || (XML_MAJOR_VERSION == 2 && 9 <= XML_MINOR_VERSION)
#define CBANG_EXPAT_LOCATION_64
#endif


namespace {
  int32_t getLine(XML_Parser parser) {
#ifdef CBANG_EXPAT_LOCATION_64
    return (int32_t)XML_GetCurrentLineNumber64(parser);
#else
    return (int32_t)XML_GetCurrentLineNumber(parser);
#endif
  }


  int32_t getColumn(XML_Parser parser) {
#ifdef CBANG_EXPAT_LOCATION_64
    return (int32_t)XML_GetCurrentColumnNumber64(parser);
#else
    return (int32_t)XML_GetCurrentColumnNumber(parser);
#endif
  }


  bool isASCII(unsigned char c) {
    return (0x20 <= c && c <= 0x7e) || c == '\t' || c == '\n' || c == '\r';
  }


  string invalidChar(unsigned char c) {
    return String::printf("Invalid character 0x%02x in XML", c);
  }
}


ExpatAdapter::ExpatAdapter() : parser(XML_ParserCreate("UTF-8")) {
  XML_SetElementHandler(
    (XML_Parser)parser, (XML_StartElementHandler)&ExpatAdapter::start,
    (XML_EndElementHandler)&ExpatAdapter::end);
  XML_SetCharacterDataHandler(
    (XML_Parser)parser, (XML_CharacterDataHandler)&ExpatAdapter::text);
  XML_SetUserData((XML_Parser)parser, this);
}


ExpatAdapter::~ExpatAdapter() {
  XML_ParserFree((XML_Parser)parser);
  parser = 0;
}


void ExpatAdapter::read(istream &stream) {
  setHandlers();

  inputSize = elements = 0;
  textLengths.clear();
  inCDATA = false;
  rawLine = 1;
  rawLineStart = 0;

  bool check = options.maxInputSize || options.asciiOnly;
  streamsize count;

  do {
    void *buf = XML_GetBuffer((XML_Parser)parser, BUFFER_SIZE);
    stream.read((char *)buf, BUFFER_SIZE);
    count = stream.gcount();

    if (check) checkInput((const char *)buf, count);

    if (!error && !XML_ParseBuffer((XML_Parser)parser, count, count == 0) &&
        !error) {
      XML_Error code = XML_GetErrorCode((XML_Parser)parser);

      error = new Exception(string("Parse failed: ") + String(code) +
                            ": " + XML_ErrorString(code), getLocation());
    }

    if (!error.isNull()) break;
  } while (count);

  names.clear();

  if (!error.isNull()) {
    Exception e(*error.get());
    error = 0;

    throw e;
  }
}


void ExpatAdapter::setError(const Exception &e) {
  if (!error.isNull()) return;
  error = new Exception(e.getMessage(), getLocation(), e);
}


FileLocation ExpatAdapter::getLocation() const {
  return FileLocation(getFilename(), getLine((XML_Parser)parser),
                      getColumn((XML_Parser)parser));
}


void ExpatAdapter::setFailure(const string &msg, int code) {
  if (!error.isNull()) return;
  error = new Exception(msg, getLocation(), code);
  XML_StopParser((XML_Parser)parser, XML_FALSE);
}


void ExpatAdapter::fail(const string &msg, int code) {
  setFailure(msg, code);
  throw Exception(*error); // The callback catches it, error is already set
}


void ExpatAdapter::setHandlers() {
  XML_Parser p = (XML_Parser)parser;
  const ParseOptions &o = options;

  XML_SetStartDoctypeDeclHandler(p, o.allowDoctype ? 0 : &doctype);
  XML_SetProcessingInstructionHandler(p, o.allowPIs ? 0 : &pi);
  XML_SetCommentHandler(p, o.allowComments ? 0 : &comment);

  bool cdata = !o.allowCDATA || o.checkRaw();
  XML_SetCdataSectionHandler(p, cdata ? &startCDATA : 0,
                             cdata ? &endCDATA : 0);
}


void ExpatAdapter::checkInput(const char *data, uint64_t length) {
  uint64_t offset = inputSize;
  inputSize += length;

  if (options.maxInputSize && options.maxInputSize < inputSize) {
    error = new Exception(SSTR("XML input larger than "
                               << options.maxInputSize << " bytes"),
                          FileLocation(getFilename()),
                          ParseOptions::LIMIT_ERROR);
    return;
  }

  if (options.asciiOnly)
    for (uint64_t i = 0; i < length; i++) {
      unsigned char c = data[i];

      if (c == '\n') {
        rawLine++;
        rawLineStart = offset + i + 1;

      } else if (!isASCII(c)) {
        // Lines from 1, columns from 0, as expat counts
        int32_t column = (int32_t)(offset + i - rawLineStart);
        error = new Exception(invalidChar(c),
                              FileLocation(getFilename(), rawLine, column),
                              ParseOptions::POLICY_ERROR);
        return;
      }
    }
}


const char *ExpatAdapter::getEventBytes(uint64_t &length) const {
  XML_Parser p = (XML_Parser)parser;

#ifdef CBANG_EXPAT_LOCATION_64
  int64_t offset;
  uint64_t size;
  const char *buf = XML_GetInputContext64(p, &offset, &size);
  length = XML_GetCurrentByteCount64(p);

#else
  int offset;
  int size;
  const char *buf = XML_GetInputContext(p, &offset, &size);
  int count = XML_GetCurrentByteCount(p);
  length = count < 0 ? 0 : count;
#endif

  if (!buf) THROW("Checking XML references or attributes requires expat "
                  "built with XML_CONTEXT_BYTES");
  if (offset < 0 || (uint64_t)size < (uint64_t)offset + length)
    THROW("Invalid XML input context");

  return buf + offset;
}


void ExpatAdapter::checkReference(const char *s, uint64_t length) {
  // The raw input from an '&' on, or of an event in a declared entity
  bool charRef = 1 < length && s[0] == '&' && s[1] == '#';

  if (charRef && !options.allowCharRefs)
    fail("XML character reference not allowed", ParseOptions::POLICY_ERROR);

  if (!charRef && !options.allowEntityRefs)
    fail("XML entity reference not allowed", ParseOptions::POLICY_ERROR);
}


void ExpatAdapter::checkASCII(const char *s, uint64_t length) {
  for (uint64_t i = 0; i < length; i++)
    if (!isASCII(s[i])) fail(invalidChar(s[i]), ParseOptions::POLICY_ERROR);
}


void ExpatAdapter::checkName(const char *name) {
  if (options.maxNameLength && options.maxNameLength < strlen(name))
    fail(SSTR("XML name longer than " << options.maxNameLength),
         ParseOptions::LIMIT_ERROR);
}


void ExpatAdapter::checkStart(const char *name, const char **attrs) {
  const ParseOptions &o = options;

  if (o.maxElements && o.maxElements <= elements++)
    fail(SSTR("More than " << o.maxElements << " XML elements"),
         ParseOptions::LIMIT_ERROR);

  if (o.maxDepth && o.maxDepth <= names.size())
    fail(SSTR("XML deeper than " << o.maxDepth), ParseOptions::LIMIT_ERROR);

  checkName(name);

  // Character references and declared entities can decode to anything
  bool decodedASCII = o.asciiOnly && (o.allowCharRefs || o.allowDoctype);

  for (unsigned i = 0; attrs[i]; i += 2) {
    if (o.maxAttributes && o.maxAttributes <= i / 2)
      fail(SSTR("<" << name << "> more than " << o.maxAttributes
                << " XML attributes"), ParseOptions::LIMIT_ERROR);

    checkName(attrs[i]);

    if (o.maxValueLength || decodedASCII) {
      uint64_t length = strlen(attrs[i + 1]);

      if (o.maxValueLength && o.maxValueLength < length)
        fail(SSTR("XML attribute value longer than " << o.maxValueLength),
             ParseOptions::LIMIT_ERROR);

      if (decodedASCII) checkASCII(attrs[i + 1], length);
    }
  }

  if (o.checkRaw()) {
    uint64_t length;
    const char *s = getEventBytes(length);

    // A start tag which does not start with '<' is in a declared entity
    if (!length || s[0] != '<') checkReference(s, length);

    // Attribute values
    char quote = 0;
    for (uint64_t i = 0; i < length; i++) {
      char c = s[i];

      if (!quote) {
        if (c == '"' || c == '\'') quote = c;

      } else if (c == quote) quote = 0;
      else if (c == '&') checkReference(s + i, length - i);
      else if ((c == '\t' || c == '\n' || c == '\r') && !o.allowAttrControls)
        fail("Tab, CR or LF in XML attribute value not allowed",
             ParseOptions::POLICY_ERROR);
    }
  }

  if (o.maxTextLength) textLengths.push_back(0);
}


void ExpatAdapter::checkText(const char *text, int len) {
  const ParseOptions &o = options;

  if (o.maxTextLength && !textLengths.empty() &&
      o.maxTextLength < (textLengths.back() += len))
    fail(SSTR("XML text longer than " << o.maxTextLength),
         ParseOptions::LIMIT_ERROR);

  if (o.asciiOnly && (o.allowCharRefs || o.allowDoctype))
    checkASCII(text, len);

  if (o.checkRaw() && !inCDATA) {
    uint64_t length;
    const char *s = getEventBytes(length);

    // Expat reports each reference separately.  An event without input, or
    // which does not start with '&' but is not raw text, is in an entity.
    if (!length || s[0] == '&') checkReference(s, length);
  }
}


void ExpatAdapter::start(ExpatAdapter *adapter, const char *name,
                            const char **_attrs) {
  if (adapter->hasError()) return;
  try {
    adapter->checkStart(name, _attrs);
    adapter->names.push_back(name);

    Attributes attrs;
    // Expat rejects duplicate attributes
    for (unsigned i = 0; _attrs[i]; i += 2)
      attrs.emplace(_attrs[i], _attrs[i + 1]);

    adapter->getHandler().startElement(name, attrs);
  } catch (const Exception &e) {
    adapter->setError(e);
  }
}


void ExpatAdapter::end(ExpatAdapter *adapter, void *data,
                          const char *_name) {
  if (adapter->hasError()) return;
  try {
    string name = adapter->names.back();
    adapter->names.pop_back();
    if (adapter->options.maxTextLength) adapter->textLengths.pop_back();

    adapter->getHandler().endElement(name);
  } catch (const Exception &e) {
    adapter->setError(e);
  }
}


void ExpatAdapter::text(ExpatAdapter *adapter,
                           const char *text, int len) {
  if (adapter->hasError()) return;
  try {
    adapter->checkText(text, len);
    adapter->getHandler().text(string(text, len));
  } catch (const Exception &e) {
    adapter->setError(e);
  }
}


void ExpatAdapter::doctype(void *adapter, const char *, const char *,
                           const char *, int) {
  ((ExpatAdapter *)adapter)->setFailure("XML DOCTYPE not allowed",
                                        ParseOptions::POLICY_ERROR);
}


void ExpatAdapter::pi(void *adapter, const char *, const char *) {
  ((ExpatAdapter *)adapter)->setFailure(
    "XML processing instruction not allowed", ParseOptions::POLICY_ERROR);
}


void ExpatAdapter::comment(void *adapter, const char *) {
  ((ExpatAdapter *)adapter)->setFailure("XML comment not allowed",
                                        ParseOptions::POLICY_ERROR);
}


void ExpatAdapter::startCDATA(void *adapter) {
  ExpatAdapter *a = (ExpatAdapter *)adapter;

  if (!a->options.allowCDATA)
    a->setFailure("XML CDATA section not allowed",
                  ParseOptions::POLICY_ERROR);

  a->inCDATA = true;
}


void ExpatAdapter::endCDATA(void *adapter) {
  ((ExpatAdapter *)adapter)->inCDATA = false;
}
