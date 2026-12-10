// Encrypted FFat record store and PSRAM search index

#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "vault_types.h"

bool dbInit();
bool dbLoadOrCreateHeader(VaultHeader &hdr);
bool dbLoadIndex();
void dbClearIndex();

bool dbLoadRecord(uint16_t id, PassRecord &outRec);
bool dbAppend(PassRecord &rec);
bool dbUpdate(uint16_t id, const PassRecord &newRec);
bool dbDelete(uint16_t id);
bool dbRekey(const char *newPin);

uint16_t        dbCount();
const ListItem *dbIndex();
uint16_t        dbSearch(const char *query, uint16_t *outIndices, uint16_t maxOut, bool favOnly = false);
