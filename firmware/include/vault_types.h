// Fixed-size vault record, PSRAM search index, and encrypted storage formats

#pragma once
#include <stdint.h>

#define MAX_PASSWORDS   30000
#define RECORD_SIZE     256
#define VAULT_SALT_LEN  16
#define VAULT_IV_LEN    12
#define VAULT_TAG_LEN   16
#define VAULT_KEY_LEN   32
#define VAULT_KDF_ITERS 10000

struct __attribute__((packed)) PassRecord {
  uint16_t id;
  uint8_t  deleted;
  char     folder[24];
  char     title[40];
  char     username[64];
  char     password[48];
  char     url[60];
  char     note[16];
  uint8_t  favorite;
};
static_assert(sizeof(PassRecord) == 256, "PassRecord must be 256 bytes");

// 30000 * 64 B = 1,920,000 B (~1.83 MB) in 8 MB OPI PSRAM
struct __attribute__((packed)) ListItem {
  uint16_t id;
  uint8_t  favorite;
  char     folder[21];
  char     title[40];
};
static_assert(sizeof(ListItem) == 64, "ListItem must be 64 bytes");

struct __attribute__((packed)) VaultHeader {
  char     magic[4];
  uint16_t version;
  uint16_t flags;
  uint32_t kdfIters;
  uint8_t  salt[VAULT_SALT_LEN];
  uint8_t  reserved[4];
};
static_assert(sizeof(VaultHeader) == 32, "VaultHeader must be 32 bytes");

// 30000 * 284 B + 32 B header = ~8.13 MB (fits 9.9 MB FFat partition)
struct __attribute__((packed)) EncryptedRecord {
  uint8_t iv[VAULT_IV_LEN];
  uint8_t ciphertext[RECORD_SIZE];
  uint8_t tag[VAULT_TAG_LEN];
};
static_assert(sizeof(EncryptedRecord) == 284, "EncryptedRecord must be 284 bytes");

#define MAX_BLE_DEVICES 8

struct __attribute__((packed)) SavedDevice {
  char    addr[18];
  uint8_t addrType;
  char    name[24];
};
static_assert(sizeof(SavedDevice) == 43, "SavedDevice must be 43 bytes");
