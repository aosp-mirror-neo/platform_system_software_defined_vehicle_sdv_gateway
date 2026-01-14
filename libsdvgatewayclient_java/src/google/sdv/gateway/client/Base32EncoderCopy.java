/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
package google.sdv.gateway.client;

// Copy of the Base32Encoder class to avoid Illegal class access errors due to
// the SDK and static client lib declaring a duplicated class.
class Base32EncoderCopy {

  // The alphabet is the same as one used in Rust.
  // https://doc.servo.org/data_encoding/constant.BASE32_DNSSEC.html
  private static final String ALPHABET = "0123456789abcdefghijklmnopqrstuv";

  // Encodes the string with base32 dns encoding.
  public static String base32DnsSec(String input) {
    if (input == null) {
      return null;
    }

    StringBuilder result = new StringBuilder();
    int buffer = 0;
    int bitsLeft = 0;

    for (int i = 0; i < input.length(); i++) {
      char c = input.charAt(i);
      buffer = (buffer << 8) | (c & 0xFF);
      bitsLeft += 8;

      while (bitsLeft >= 5) {
        int index = (buffer >> (bitsLeft - 5)) & 0x1F;
        result.append(ALPHABET.charAt(index));
        bitsLeft -= 5;
      }
    }

    if (bitsLeft > 0) {
      int index = (buffer << (5 - bitsLeft)) & 0x1F;
      result.append(ALPHABET.charAt(index));
    }

    return result.toString();
  }
}
