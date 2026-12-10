// PBKDF2-HMAC-SHA256 key derivation and AES-256-GCM record encryption

#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "mbedtls/gcm.h"
#include "vault_types.h"

bool aesVaultInitCtx(mbedtls_gcm_context &ctx, const char *pin,
                     const uint8_t salt[VAULT_SALT_LEN], uint32_t iters);
bool aesVaultEncryptWith(mbedtls_gcm_context &ctx, const PassRecord &plain,
                         EncryptedRecord &enc);

bool aesVaultUnlock(const char *pin, const uint8_t salt[VAULT_SALT_LEN], uint32_t iters);
void aesVaultLock();
bool aesVaultIsUnlocked();

bool aesVaultEncryptRecord(const PassRecord &plain, EncryptedRecord &enc);
bool aesVaultDecryptRecord(const EncryptedRecord &enc, PassRecord &plain);
void aesVaultGenSalt(uint8_t outSalt[VAULT_SALT_LEN]);
