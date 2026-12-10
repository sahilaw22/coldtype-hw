#include "ffat_store.h"
#include "../crypto/aes_vault.h"
#include "mbedtls/platform_util.h"
#include <Arduino.h>
#include <FFat.h>
#include <ctype.h>
#include <string.h>

static const char *const DB_PATH     = "/db.bin";
static const char *const DB_TMP_PATH = "/db_tmp.bin";
static const char        DB_MAGIC[4] = {'C', 'T', 'V', '1'};

static ListItem *s_index = nullptr;
static uint16_t  s_count = 0;
static uint16_t  s_maxId = 0;

static void fillListItem(ListItem &li, const PassRecord &rec) {
  li.id = rec.id;
  li.favorite = rec.favorite;
  strncpy(li.folder, rec.folder, sizeof(li.folder) - 1);
  li.folder[sizeof(li.folder) - 1] = '\0';
  strncpy(li.title, rec.title, sizeof(li.title) - 1);
  li.title[sizeof(li.title) - 1] = '\0';
}

static bool containsInsensitive(const char *haystack, const char *needle) {
  if (!needle || !needle[0]) return true;
  for (const char *p = haystack; *p; p++) {
    const char *h = p;
    const char *n = needle;
    while (*h && *n && tolower((unsigned char)*h) == tolower((unsigned char)*n)) {
      h++;
      n++;
    }
    if (!*n) return true;
  }
  return false;
}

static bool writeHeader(File &f, const VaultHeader &hdr) {
  return f.write((const uint8_t *)&hdr, sizeof(hdr)) == sizeof(hdr);
}

static bool readHeader(File &f, VaultHeader &hdr) {
  if (f.read((uint8_t *)&hdr, sizeof(hdr)) != sizeof(hdr)) return false;
  return (memcmp(hdr.magic, DB_MAGIC, sizeof(DB_MAGIC)) == 0 && hdr.version == 1);
}

static File openDbRead(VaultHeader &hdr) {
  File f = FFat.open(DB_PATH, "r");
  if (!f) return File();
  if (!readHeader(f, hdr)) {
    f.close();
    return File();
  }
  return f;
}

static bool replaceWithTemp() {
  FFat.remove(DB_PATH);
  return FFat.rename(DB_TMP_PATH, DB_PATH);
}

bool dbInit() {
  if (!s_index) {
    s_index = (ListItem *)ps_malloc((size_t)MAX_PASSWORDS * sizeof(ListItem));
    if (!s_index) {
      Serial.println("[DB] ps_malloc failed for index");
      return false;
    }
  }
  dbClearIndex();

  if (!FFat.begin(true)) {
    Serial.println("[DB] FFat mount failed");
    return false;
  }
  return true;
}

bool dbLoadOrCreateHeader(VaultHeader &hdr) {
  if (FFat.exists(DB_PATH)) {
    File f = openDbRead(hdr);
    if (!f) return false;
    f.close();
    return true;
  }

  memset(&hdr, 0, sizeof(hdr));
  memcpy(hdr.magic, DB_MAGIC, sizeof(DB_MAGIC));
  hdr.version = 1;
  hdr.kdfIters = VAULT_KDF_ITERS;
  aesVaultGenSalt(hdr.salt);

  // Use "w" on creation: FFat.open(..., "a") fails silently when /db.bin is missing
  File f = FFat.open(DB_PATH, "w");
  if (!f) return false;
  bool ok = writeHeader(f, hdr);
  f.flush();
  f.close();
  return ok;
}

void dbClearIndex() {
  s_count = 0;
  s_maxId = 0;
  if (s_index) {
    mbedtls_platform_zeroize(s_index, (size_t)MAX_PASSWORDS * sizeof(ListItem));
  }
}

bool dbLoadIndex() {
  dbClearIndex();
  if (!s_index || !aesVaultIsUnlocked()) return false;

  VaultHeader hdr;
  File f = openDbRead(hdr);
  if (!f) return false;

  EncryptedRecord enc;
  PassRecord rec;
  while (f.available() >= (int)sizeof(enc) && s_count < MAX_PASSWORDS) {
    if (f.read((uint8_t *)&enc, sizeof(enc)) != sizeof(enc) ||
        !aesVaultDecryptRecord(enc, rec)) {
      mbedtls_platform_zeroize(&rec, sizeof(rec));
      f.close();
      dbClearIndex();
      return false;
    }
    if (rec.id > s_maxId) s_maxId = rec.id;
    if (!rec.deleted) fillListItem(s_index[s_count++], rec);
  }

  mbedtls_platform_zeroize(&rec, sizeof(rec));
  f.close();
  return true;
}

bool dbLoadRecord(uint16_t id, PassRecord &outRec) {
  if (!aesVaultIsUnlocked()) return false;

  VaultHeader hdr;
  File f = openDbRead(hdr);
  if (!f) return false;

  EncryptedRecord enc;
  PassRecord rec;
  bool found = false;
  while (f.available() >= (int)sizeof(enc)) {
    if (f.read((uint8_t *)&enc, sizeof(enc)) != sizeof(enc) ||
        !aesVaultDecryptRecord(enc, rec)) {
      break;
    }
    if (!rec.deleted && rec.id == id) {
      outRec = rec;
      found = true;
      break;
    }
  }

  mbedtls_platform_zeroize(&rec, sizeof(rec));
  f.close();
  return found;
}

bool dbAppend(PassRecord &rec) {
  if (!s_index || !aesVaultIsUnlocked() || s_count >= MAX_PASSWORDS) return false;

  if (rec.id == 0) rec.id = (uint16_t)(s_maxId + 1);
  rec.deleted = 0;

  EncryptedRecord enc;
  if (!aesVaultEncryptRecord(rec, enc)) return false;

  VaultHeader hdr;
  if (!FFat.exists(DB_PATH) && !dbLoadOrCreateHeader(hdr)) return false;

  // Existing file uses "a"; missing file already handled by dbLoadOrCreateHeader("w")
  File f = FFat.open(DB_PATH, "a");
  if (!f) return false;
  size_t wrote = f.write((const uint8_t *)&enc, sizeof(enc));
  f.flush();
  f.close();
  if (wrote != sizeof(enc)) return false;

  if (rec.id > s_maxId) s_maxId = rec.id;
  fillListItem(s_index[s_count++], rec);
  return true;
}

static bool dbRewrite(uint16_t targetId, const PassRecord *replacement, bool deleteTarget) {
  if (!aesVaultIsUnlocked()) return false;

  VaultHeader hdr;
  File src = openDbRead(hdr);
  if (!src) return false;

  File dst = FFat.open(DB_TMP_PATH, "w");
  if (!dst || !writeHeader(dst, hdr)) {
    src.close();
    if (dst) dst.close();
    FFat.remove(DB_TMP_PATH);
    return false;
  }

  EncryptedRecord enc;
  PassRecord rec;
  bool matched = false;
  bool ioOk = true;

  while (src.available() >= (int)sizeof(enc)) {
    if (src.read((uint8_t *)&enc, sizeof(enc)) != sizeof(enc) ||
        !aesVaultDecryptRecord(enc, rec)) {
      ioOk = false;
      break;
    }

    if (!rec.deleted && rec.id == targetId) {
      matched = true;
      if (deleteTarget) {
        rec.deleted = 1;
      } else if (replacement) {
        rec = *replacement;
        rec.id = targetId;
        rec.deleted = 0;
      }
    }

    EncryptedRecord outEnc;
    if (!aesVaultEncryptRecord(rec, outEnc) ||
        dst.write((const uint8_t *)&outEnc, sizeof(outEnc)) != sizeof(outEnc)) {
      ioOk = false;
      break;
    }
  }

  mbedtls_platform_zeroize(&rec, sizeof(rec));
  src.close();
  dst.flush();
  dst.close();

  if (!ioOk || !matched || !replaceWithTemp()) {
    FFat.remove(DB_TMP_PATH);
    return false;
  }
  return dbLoadIndex();
}

bool dbUpdate(uint16_t id, const PassRecord &newRec) {
  return dbRewrite(id, &newRec, false);
}

bool dbDelete(uint16_t id) {
  return dbRewrite(id, nullptr, true);
}

bool dbRekey(const char *newPin) {
  if (!newPin || !aesVaultIsUnlocked()) return false;

  VaultHeader hdr;
  File src = openDbRead(hdr);
  if (!src) return false;

  aesVaultGenSalt(hdr.salt);
  // Encrypt temp vault with a separate context so active key stays intact on failure
  mbedtls_gcm_context nextGcm;
  if (!aesVaultInitCtx(nextGcm, newPin, hdr.salt, hdr.kdfIters)) {
    src.close();
    return false;
  }

  File dst = FFat.open(DB_TMP_PATH, "w");
  bool ioOk = dst && writeHeader(dst, hdr);
  EncryptedRecord inEnc, outEnc;
  PassRecord rec;

  while (ioOk && src.available() >= (int)sizeof(inEnc)) {
    if (src.read((uint8_t *)&inEnc, sizeof(inEnc)) != sizeof(inEnc) ||
        !aesVaultDecryptRecord(inEnc, rec)) {
      ioOk = false;
      break;
    }
    if (rec.deleted) continue;
    ioOk = aesVaultEncryptWith(nextGcm, rec, outEnc) &&
           (dst.write((const uint8_t *)&outEnc, sizeof(outEnc)) == sizeof(outEnc));
  }

  mbedtls_platform_zeroize(&rec, sizeof(rec));
  mbedtls_gcm_free(&nextGcm);
  src.close();
  if (dst) {
    dst.flush();
    dst.close();
  }

  if (!ioOk || !replaceWithTemp()) {
    FFat.remove(DB_TMP_PATH);
    return false;
  }

  if (!aesVaultUnlock(newPin, hdr.salt, hdr.kdfIters)) return false;
  return dbLoadIndex();
}

uint16_t dbCount() { return s_count; }

const ListItem *dbIndex() { return s_index; }

uint16_t dbSearch(const char *query, uint16_t *outIndices, uint16_t maxOut, bool favOnly) {
  if (!s_index || !outIndices || maxOut == 0) return 0;

  uint16_t hits = 0;
  for (uint16_t i = 0; i < s_count && hits < maxOut; i++) {
    if (favOnly && !s_index[i].favorite) continue;
    if (containsInsensitive(s_index[i].title, query) ||
        containsInsensitive(s_index[i].folder, query)) {
      outIndices[hits++] = i;
    }
  }
  return hits;
}
