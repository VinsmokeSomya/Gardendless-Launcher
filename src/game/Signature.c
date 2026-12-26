/* SPDX-License-Identifier: Apache-2.0 */
#include "Signature.h"
#include "../launcher/UpdateKey.h"
#include <windows.h>
#include <bcrypt.h>
#include <stdio.h>
#include <string.h>

bool signed_by_us(const char *text, size_t length, const char *signature)
{
    BCRYPT_ALG_HANDLE hashing = NULL, signing = NULL;
    BCRYPT_KEY_HANDLE key = NULL;
    BYTE sum[32], bytes[64];
    if (strlen(signature) != 128 || strspn(signature, "0123456789abcdef") != 128) return false;
    for (int i = 0; i < 64; i++) { unsigned v; sscanf(signature + i * 2, "%2x", &v); bytes[i] = (BYTE)v; }
    bool ok = !BCryptOpenAlgorithmProvider(&hashing, BCRYPT_SHA256_ALGORITHM, NULL, 0) && !BCryptHash(hashing, NULL, 0, (PUCHAR)text, (ULONG)length, sum, 32) &&
              !BCryptOpenAlgorithmProvider(&signing, BCRYPT_ECDSA_P256_ALGORITHM, NULL, 0) &&
              !BCryptImportKeyPair(signing, NULL, BCRYPT_ECCPUBLIC_BLOB, &key, (PUCHAR)update_key, sizeof update_key, 0) && !BCryptVerifySignature(key, NULL, sum, 32, bytes, 64, 0);
    if (key) BCryptDestroyKey(key);
    if (signing) BCryptCloseAlgorithmProvider(signing, 0);
    if (hashing) BCryptCloseAlgorithmProvider(hashing, 0);
    return ok;
}
