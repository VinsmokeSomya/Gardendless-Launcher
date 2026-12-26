/* SPDX-License-Identifier: Apache-2.0 */
/* Is this text signed with our update key? The key's public half is in ../launcher/UpdateKey.h. */
#pragma once
#include <stdbool.h>
#include <stddef.h>

/* `signature`: 128 letters and numbers, ECDSA P-256 over the text's SHA-256. */
bool signed_by_us(const char *text, size_t length, const char *signature);
