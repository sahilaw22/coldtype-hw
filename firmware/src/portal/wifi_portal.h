#pragma once
#include <stdbool.h>
#include <stddef.h>

void        wifiPortalStart();
void        wifiPortalStop();
bool        wifiPortalLoop();
bool        wifiPortalActive();
const char *wifiPortalSsid();
const char *wifiPortalPass();
const char *wifiPortalCode();
int         wifiPortalImportedCount();
void        wifiPortalIp(char *out, size_t maxLen);
