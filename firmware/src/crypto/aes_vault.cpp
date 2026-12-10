#include "aes_vault.h"
#include "esp_random.h"
#include "mbedtls/md.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/platform_util.h"
#include <string.h>

static mbedtls_gcm_context s_gcm;
static bool                s_unlocked = false;

static bool deriveKey(const char *pin, const uint8_t salt[VAULT_SALT_LEN],
                      uint32_t iters, uint8_t outKey[VAULT_KEY_LEN]) {
  if (!pin || !salt || iters == 0) return false;

  mbedtls_md_context_t md;
  mbedtls_md_init(&md);
  const mbedtls_md_info_t *info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if (!info || mbedtls_md_setup(&md, info, 1) != 0) {
    mbedtls_md_free(&md);
    return false;
  }

  int rc = mbedtls_pkcs5_pbkdf2_hmac(&md,
                                     (const unsigned char *)pin, strlen(pin),
                                     salt, VAULT_SALT_LEN,
                                     iters, VAULT_KEY_LEN, outKey);
  mbedtls_md_free(&md);
  return (rc == 0);
}

bool aesVaultInitCtx(mbedtls_gcm_context &ctx, const char *pin,
                     const uint8_t salt[VAULT_SALT_LEN], uint32_t iters) {
  uint8_t key[VAULT_KEY_LEN];
  if (!deriveKey(pin, salt, iters, key)) {
    mbedtls_platform_zeroize(key, sizeof(key));
    return false;
  }

  mbedtls_gcm_init(&ctx);
  int rc = mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, key, VAULT_KEY_LEN * 8);
  mbedtls_platform_zeroize(key, sizeof(key));
  if (rc != 0) {
    mbedtls_gcm_free(&ctx);
    return false;
  }
  return true;
}

bool aesVaultEncryptWith(mbedtls_gcm_context &ctx, const PassRecord &plain,
                         EncryptedRecord &enc) {
  esp_fill_random(enc.iv, VAULT_IV_LEN);
  int rc = mbedtls_gcm_crypt_and_tag(&ctx, MBEDTLS_GCM_ENCRYPT, RECORD_SIZE,
                                     enc.iv, VAULT_IV_LEN, nullptr, 0,
                                     (const unsigned char *)&plain,
                                     enc.ciphertext, VAULT_TAG_LEN, enc.tag);
  return (rc == 0);
}

bool aesVaultUnlock(const char *pin, const uint8_t salt[VAULT_SALT_LEN], uint32_t iters) {
  aesVaultLock();
  if (!aesVaultInitCtx(s_gcm, pin, salt, iters)) return false;
  s_unlocked = true;
  return true;
}

void aesVaultLock() {
  if (!s_unlocked) return;
  mbedtls_gcm_free(&s_gcm);
  s_unlocked = false;
}

bool aesVaultIsUnlocked() { return s_unlocked; }

void aesVaultGenSalt(uint8_t outSalt[VAULT_SALT_LEN]) {
  esp_fill_random(outSalt, VAULT_SALT_LEN);
}

bool aesVaultEncryptRecord(const PassRecord &plain, EncryptedRecord &enc) {
  return s_unlocked && aesVaultEncryptWith(s_gcm, plain, enc);
}

bool aesVaultDecryptRecord(const EncryptedRecord &enc, PassRecord &plain) {
  if (!s_unlocked) return false;

  int rc = mbedtls_gcm_auth_decrypt(&s_gcm, RECORD_SIZE,
                                    enc.iv, VAULT_IV_LEN, nullptr, 0,
                                    enc.tag, VAULT_TAG_LEN,
                                    enc.ciphertext, (unsigned char *)&plain);
  if (rc != 0) {
    mbedtls_platform_zeroize(&plain, sizeof(plain));
    return false;
  }
  return true;
}
