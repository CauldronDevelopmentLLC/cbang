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


// KeyContext's string methods must return only the bytes OpenSSL wrote, not
// the maximum length it asked for.  RSA decryption, RSA signature recovery
// and ECDSA signatures are usually shorter than their maximum.

#include <cbang/openssl/KeyContext.h>
#include <cbang/openssl/KeyPair.h>
#include <cbang/Catch.h>

#include <iostream>

using namespace std;
using namespace cb;


int main(int argc, char *argv[]) {
  try {
    string msg = "Folding@home";

    KeyPair rsa;
    rsa.generateRSA(2048);

    KeyContext enc(rsa);
    enc.encryptInit();
    enc.setRSAPadding(KeyContext::PKCS1_OAEP_PADDING);
    string cipher = enc.encrypt(msg);

    KeyContext dec(rsa);
    dec.decryptInit();
    dec.setRSAPadding(KeyContext::PKCS1_OAEP_PADDING);
    string plain = dec.decrypt(cipher);
    cout << "rsa decrypt " << (plain == msg ? "ok" : "wrong length " +
                               String(plain.size())) << endl;

    KeyContext sig(rsa);
    sig.signInit();
    sig.setRSAPadding(KeyContext::PKCS1_PADDING);
    string signature = sig.sign(msg);

    KeyContext rec(rsa);
    rec.verifyRecoverInit();
    rec.setRSAPadding(KeyContext::PKCS1_PADDING);
    string recovered = rec.verifyRecover(signature);
    cout << "rsa recover " << (recovered == msg ? "ok" : "wrong length " +
                               String(recovered.size())) << endl;

    // A DER ECDSA signature is at most 72 bytes for P-256, often fewer.  With
    // trailing bytes verification fails, so try enough to hit a short one.
    KeyPair ec;
    ec.generateEC("prime256v1");

    unsigned failed = 0;
    for (unsigned i = 0; i < 32; i++) {
      string digest = msg + String(i);
      digest.resize(32, ' ');

      KeyContext ecSig(ec);
      ecSig.signInit();
      string s = ecSig.sign(digest);

      KeyContext ecVerify(ec);
      ecVerify.verifyInit();
      try {ecVerify.verify(s, digest);} catch (const Exception &) {failed++;}
    }
    cout << "ec sign " << (failed ? "failed " + String(failed) : "ok") << endl;

    return 0;
  } CATCH_ERROR;

  return 1;
}
