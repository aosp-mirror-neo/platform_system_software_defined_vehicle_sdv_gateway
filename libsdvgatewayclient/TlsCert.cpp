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

#define LOG_TAG "libsdvgatewayclient"

#include "TlsCert.h"

#include "Conversion.h"
#include "SdvGatewayClientImpl.h"

#include <log/log.h>
#include <openssl/asn1.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/sha.h>
#include <openssl/x509v3.h>

#include <memory>

namespace android::sdv::gateway::client {

std::array<uint8_t, 32> sha256(const uint8_t* inputBytes, size_t inputBytesCount) {
    std::array<uint8_t, SHA256_DIGEST_LENGTH> result;
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, inputBytes, inputBytesCount);
    SHA256_Final(result.data(), &sha256);
    return result;
}

std::string base32DnsSec(const std::array<uint8_t, 32>& input) {
    // The alphabet is the same as one used in Rust.
    // https://doc.servo.org/data_encoding/constant.BASE32_DNSSEC.html
    const std::string alphabet = "0123456789abcdefghijklmnopqrstuv";

    std::string result;
    int bitsLeft = 0;
    uint32_t buffer = 0;

    for (uint8_t c : input) {
        buffer = (buffer << 8) | static_cast<uint8_t>(c);
        bitsLeft += 8;

        while (bitsLeft >= 5) {
            int i = (buffer >> (bitsLeft - 5)) & 31;
            result += alphabet[i];
            bitsLeft -= 5;
        }
    }

    if (bitsLeft > 0) {
        int i = (buffer << (5 - bitsLeft)) & 31;
        result += alphabet[i];
    }

    return result;
}

namespace {

using bssl::UniquePtr;
using Stack_GENERAL_NAME = STACK_OF(GENERAL_NAME);
using Stack_X509_EXTENSION = STACK_OF(X509_EXTENSION);

// Generates an OpenSSL key pair containing an EC private key. The private key uses the P256 curve
// and can be used to generate a PEM containing the public key and a certificate signing request.
ASDVGateway_StatusCode_t generateKeyPair(UniquePtr<EVP_PKEY>* outKeyPair,
                                         ASDVGateway_Status_t* outStatus) {
    UniquePtr<EC_KEY> ecKey(EC_KEY_new_by_curve_name(NID_X9_62_prime256v1));
    if (ecKey == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "Failed to create EC key",
                                      outStatus);
    }

    if (!EC_KEY_generate_key(ecKey.get())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "Failed to generate EC key",
                                      outStatus);
    }

    UniquePtr<EVP_PKEY> pkey(EVP_PKEY_new());
    if (pkey == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "Failed to create pkey",
                                      outStatus);
    }

    if (!EVP_PKEY_assign_EC_KEY(pkey.get(), ecKey.release())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL, "Failed to make key pair",
                                      outStatus);
    }

    *outKeyPair = std::move(pkey);
    return ASDVGateway_StatusCode_OK;
}

// Returns the private key in PEM format.
ASDVGateway_StatusCode_t privateKeyToPemString(EVP_PKEY* pkey, std::string* outPemPrivateKey,
                                               ASDVGateway_Status_t* outStatus) {
    UniquePtr<BIO> tempMemoryBio(BIO_new(BIO_s_mem()));
    if (tempMemoryBio == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to allocate temp mem BIO for EVP_PKEY", outStatus);
    }
    if (!PEM_write_bio_PrivateKey(tempMemoryBio.get(), pkey, nullptr, nullptr, 0, nullptr,
                                  nullptr)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to write EVP_PKEY to BIO", outStatus);
    }

    const char* buffer = nullptr;
    size_t len;
    if (!BIO_mem_contents(tempMemoryBio.get(), reinterpret_cast<const uint8_t**>(&buffer), &len)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to get BIO mem content of EVP_PKEY", outStatus);
    }
    *outPemPrivateKey = std::string(buffer, len);
    return ASDVGateway_StatusCode_OK;
}

// Returns the X509 certificate signing request in PEM format.
ASDVGateway_StatusCode_t csrToPemString(X509_REQ* csr, std::string* outPemPrivateKey,
                                        ASDVGateway_Status_t* outStatus) {
    UniquePtr<BIO> tempMemoryBio(BIO_new(BIO_s_mem()));
    if (tempMemoryBio == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to allocate temp mem BIO for X509_REQ", outStatus);
    }
    if (!PEM_write_bio_X509_REQ(tempMemoryBio.get(), csr)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to write X509_REQ to BIO", outStatus);
    }

    const char* buffer = nullptr;
    size_t len;
    if (!BIO_mem_contents(tempMemoryBio.get(), reinterpret_cast<const uint8_t**>(&buffer), &len)) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to get BIO mem content of X509_REQ", outStatus);
    }

    *outPemPrivateKey = std::string(buffer, len);
    return ASDVGateway_StatusCode_OK;
}

}  // namespace

ASDVGateway_StatusCode_t generatePrivKeyAndTlsCertRequest(
        const std::string& subjectAlternativeName,
        PrivKeyAndTlsCertRequest* outPrivKeyAndTlsCertRequest, ASDVGateway_Status_t* outStatus) {
    PrivKeyAndTlsCertRequest result;

    UniquePtr<EVP_PKEY> pkey = nullptr;
    ASDVGateway_StatusCode_t statusCode = generateKeyPair(&pkey, outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }
    statusCode = privateKeyToPemString(pkey.get(), &(result.privateKeyPem), outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    UniquePtr<X509_REQ> csr(X509_REQ_new());
    if (csr == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to allocate new X509_REQ", outStatus);
    }

    if (!X509_REQ_set_pubkey(csr.get(), pkey.get())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to set X509_REQ public key", outStatus);
    }

    X509V3_CTX x509v3Ctx;
    memset(&x509v3Ctx, 0, sizeof(x509v3Ctx));
    X509V3_set_ctx(&x509v3Ctx, nullptr, nullptr, csr.get(), nullptr, 0);

    bssl::UniquePtr<ASN1_STRING> sanValueAsn1(ASN1_STRING_type_new(V_ASN1_IA5STRING));
    if (sanValueAsn1 == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to create ASN1 string for SAN", outStatus);
    }
    ASN1_STRING_set(sanValueAsn1.get(), subjectAlternativeName.data(),
                    subjectAlternativeName.length());
    bssl::UniquePtr<GENERAL_NAME> sanGenName(GENERAL_NAME_new());
    if (sanGenName == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to create GeneralName for SAN", outStatus);
    }
    sanGenName->type = GEN_DNS;
    sanGenName->d.dNSName = sanValueAsn1.release();
    UniquePtr<Stack_GENERAL_NAME> sanStack(sk_GENERAL_NAME_new_null());
    if (sanStack == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to create GeneralName stack for SAN", outStatus);
    }
    sk_GENERAL_NAME_push(sanStack.get(), sanGenName.release());

    UniquePtr<X509_EXTENSION> sanExt(X509V3_EXT_i2d(NID_subject_alt_name, false, sanStack.get()));
    if (sanExt == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to create X509v3 extension", outStatus);
    }
    UniquePtr<Stack_X509_EXTENSION> extStack(sk_X509_EXTENSION_new_null());
    if (extStack == nullptr) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to create X509v3 extension stack", outStatus);
    }
    sk_X509_EXTENSION_push(extStack.get(), sanExt.release());

    if (!X509_REQ_add_extensions(csr.get(), extStack.get())) {
        return fillStatusIfFirstError(ASDVGateway_StatusCode_INTERNAL,
                                      "Failed to add extensions to X509_REQ", outStatus);
    }

    X509_REQ_sign(csr.get(), pkey.get(), EVP_sha256());
    statusCode = csrToPemString(csr.get(), &(result.certRequestPem), outStatus);
    if (statusCode != ASDVGateway_StatusCode_OK) {
        return statusCode;
    }

    *outPrivKeyAndTlsCertRequest = result;
    return ASDVGateway_StatusCode_OK;
}

}  // namespace android::sdv::gateway::client
