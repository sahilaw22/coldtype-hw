#include "wifi_portal.h"
#include "portal_html.h"
#include "theme.h"
#include "crypto/aes_vault.h"
#include "storage/ffat_store.h"
#include "hid/hid_bridge.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <esp_random.h>
#include <mbedtls/platform_util.h>
#include <string.h>

namespace {
constexpr uint32_t kIdleTimeoutMs = 180000UL;
const char kSsid[]                = "ColdType-Setup";
const char kPassChars[]           = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

WebServer  s_srv(80);
DNSServer  s_dns;
bool       s_active     = false;
bool       s_bleWasOn   = false;
char       s_pass[12]   = {0};
char       s_code[7]    = {0};
uint32_t   s_lastSeenMs = 0;
int        s_imported   = 0;
bool       s_needReload = false;

bool isAuthorized() {
  if (!aesVaultIsUnlocked() || s_code[0] == '\0') return false;
  return s_srv.arg("code") == s_code;
}

bool saveEntry(const char *title, const char *user, const char *pass, const char *url) {
  if (!title || !title[0] || !user || !user[0] || !pass || !pass[0]) return false;

  PassRecord rec;
  memset(&rec, 0, sizeof(rec));
  strncpy(rec.title,    title, sizeof(rec.title) - 1);
  strncpy(rec.username, user,  sizeof(rec.username) - 1);
  strncpy(rec.password, pass,  sizeof(rec.password) - 1);
  if (url && url[0]) {
    strncpy(rec.url,    url, sizeof(rec.url) - 1);
    strncpy(rec.folder, url, sizeof(rec.folder) - 1);
  }
  bool ok = dbAppend(rec);
  mbedtls_platform_zeroize(&rec, sizeof(rec));
  return ok;
}

void splitCsvLine(const String &line, char sep, String out[], int maxCols) {
  for (int i = 0; i < maxCols; i++) out[i] = "";
  int col = 0;
  bool inQuotes = false;

  for (int i = 0; i < (int)line.length() && col < maxCols; i++) {
    char c = line.charAt(i);
    if (c == '"') {
      if (inQuotes && i + 1 < (int)line.length() && line.charAt(i + 1) == '"') {
        out[col] += '"';
        i++;
      } else {
        inQuotes = !inQuotes;
      }
    } else if (c == sep && !inQuotes) {
      out[col].trim();
      col++;
    } else {
      out[col] += c;
    }
  }
  if (col < maxCols) out[col].trim();
}

String jsonEscape(const char *s) {
  String out;
  if (!s) return out;
  for (const char *p = s; *p; p++) {
    unsigned char c = (unsigned char)*p;
    if (c < 0x20) continue;
    if (c == '"' || c == '\\') out += '\\';
    out += (char)c;
  }
  return out;
}

String csvEscape(const char *s) {
  String v(s ? s : "");
  if (v.indexOf(',') >= 0 || v.indexOf('"') >= 0) {
    v.replace("\"", "\"\"");
    return "\"" + v + "\"";
  }
  return v;
}

void handleRoot() {
  s_lastSeenMs = millis();
  s_srv.send_P(200, "text/html", PORTAL_HTML);
}

void handleNotFound() {
  s_lastSeenMs = millis();
  s_srv.sendHeader("Location", String("http://") + WiFi.softAPIP().toString(), true);
  s_srv.send(302, "text/plain", "");
}

void handleList() {
  s_lastSeenMs = millis();
  if (!isAuthorized()) { s_srv.send(403, "application/json", "[]"); return; }

  s_srv.setContentLength(CONTENT_LENGTH_UNKNOWN);
  s_srv.send(200, "application/json", "");
  s_srv.sendContent("[");

  const ListItem *idx = dbIndex();
  uint16_t count = dbCount();
  PassRecord rec;
  bool first = true;

  for (uint16_t i = 0; i < count && idx; i++) {
    if (!dbLoadRecord(idx[i].id, rec)) continue;
    String item = first ? "" : ",";
    first = false;
    item += "{\"id\":" + String(rec.id)
          + ",\"title\":\"" + jsonEscape(rec.title) + "\""
          + ",\"user\":\""  + jsonEscape(rec.username) + "\""
          + ",\"pass\":\""  + jsonEscape(rec.password) + "\""
          + ",\"url\":\""   + jsonEscape(rec.url) + "\"}";
    s_srv.sendContent(item);
    mbedtls_platform_zeroize(&rec, sizeof(rec));
  }
  s_srv.sendContent("]");
  s_srv.sendContent("");
}

void handleSave() {
  s_lastSeenMs = millis();
  if (!isAuthorized()) { s_srv.send(403, "text/plain", "bad code"); return; }

  int added = 0;
  String bulk = s_srv.arg("bulk");
  if (bulk.length() > 0) {
    int pos = 0;
    bool firstLine = true;
    bool chromeCsv = false;

    while (pos < (int)bulk.length()) {
      int nl = bulk.indexOf('\n', pos);
      if (nl < 0) nl = bulk.length();
      String line = bulk.substring(pos, nl);
      line.trim();
      pos = nl + 1;
      if (line.length() == 0) continue;

      if (firstLine) {
        firstLine = false;
        String lower = line;
        lower.toLowerCase();
        chromeCsv = (lower.indexOf("password") >= 0 && lower.indexOf("url") >= 0);
        if (chromeCsv) continue;
      }

      char sep = (line.indexOf('\t') >= 0) ? '\t' : ',';
      String cols[4];
      splitCsvLine(line, sep, cols, 4);
      bool ok = chromeCsv
        ? saveEntry(cols[0].c_str(), cols[2].c_str(), cols[3].c_str(), cols[1].c_str())
        : saveEntry(cols[0].c_str(), cols[1].c_str(), cols[2].c_str(), cols[3].c_str());
      if (ok) added++;
    }
  } else {
    if (saveEntry(s_srv.arg("title").c_str(), s_srv.arg("user").c_str(),
                  s_srv.arg("pass").c_str(),  s_srv.arg("url").c_str())) {
      added++;
    }
  }

  s_imported += added;
  if (added > 0) {
    s_needReload = true;
    ledSet(0x10B981, 160);
  }
  s_srv.send(200, "text/plain", String(added));
}

void handleEdit() {
  s_lastSeenMs = millis();
  if (!isAuthorized()) { s_srv.send(403, "text/plain", "bad code"); return; }

  uint16_t id = (uint16_t)s_srv.arg("id").toInt();
  String title = s_srv.arg("title");
  String user  = s_srv.arg("user");
  String pass  = s_srv.arg("pass");
  String url   = s_srv.arg("url");
  title.trim();
  user.trim();
  url.trim();
  if (title.length() == 0 || user.length() == 0 || pass.length() == 0) {
    s_srv.send(400, "text/plain", "missing fields");
    return;
  }

  PassRecord rec;
  if (!dbLoadRecord(id, rec)) {
    s_srv.send(404, "text/plain", "notfound");
    return;
  }

  strncpy(rec.title,    title.c_str(), sizeof(rec.title) - 1);
  strncpy(rec.username, user.c_str(),  sizeof(rec.username) - 1);
  strncpy(rec.password, pass.c_str(),  sizeof(rec.password) - 1);
  strncpy(rec.url,      url.c_str(),   sizeof(rec.url) - 1);
  rec.title[sizeof(rec.title) - 1]       = '\0';
  rec.username[sizeof(rec.username) - 1] = '\0';
  rec.password[sizeof(rec.password) - 1] = '\0';
  rec.url[sizeof(rec.url) - 1]           = '\0';
  if (rec.url[0]) {
    strncpy(rec.folder, rec.url, sizeof(rec.folder) - 1);
    rec.folder[sizeof(rec.folder) - 1] = '\0';
  }

  bool ok = dbUpdate(id, rec);
  mbedtls_platform_zeroize(&rec, sizeof(rec));
  if (ok) s_needReload = true;
  s_srv.send(ok ? 200 : 404, "text/plain", ok ? "ok" : "notfound");
}

void handleDelete() {
  s_lastSeenMs = millis();
  if (!isAuthorized()) { s_srv.send(403, "text/plain", "bad code"); return; }

  uint16_t id = (uint16_t)s_srv.arg("id").toInt();
  bool ok = dbDelete(id);
  if (ok) s_needReload = true;
  s_srv.send(ok ? 200 : 404, "text/plain", ok ? "ok" : "notfound");
}

void handleExport() {
  s_lastSeenMs = millis();
  if (!isAuthorized()) { s_srv.send(403, "text/plain", "bad code"); return; }

  s_srv.sendHeader("Content-Disposition", "attachment; filename=coldtype-vault.csv");
  s_srv.setContentLength(CONTENT_LENGTH_UNKNOWN);
  s_srv.send(200, "text/csv", "");
  s_srv.sendContent("title,username,password,url\n");

  const ListItem *idx = dbIndex();
  uint16_t count = dbCount();
  PassRecord rec;

  for (uint16_t i = 0; i < count && idx; i++) {
    if (!dbLoadRecord(idx[i].id, rec)) continue;
    String row = csvEscape(rec.title) + "," + csvEscape(rec.username) + ","
               + csvEscape(rec.password) + "," + csvEscape(rec.url) + "\n";
    s_srv.sendContent(row);
    mbedtls_platform_zeroize(&rec, sizeof(rec));
  }
  s_srv.sendContent("");
}
}

bool wifiPortalActive()        { return s_active; }
const char *wifiPortalSsid()   { return kSsid; }
const char *wifiPortalPass()   { return s_pass; }
const char *wifiPortalCode()   { return s_code; }
int wifiPortalImportedCount()  { return s_imported; }

void wifiPortalIp(char *out, size_t maxLen) {
  if (!out || maxLen == 0) return;
  String ip = WiFi.softAPIP().toString();
  strncpy(out, ip.c_str(), maxLen - 1);
  out[maxLen - 1] = '\0';
}

void wifiPortalStart() {
  if (s_active || !aesVaultIsUnlocked()) return;

  size_t charCount = sizeof(kPassChars) - 1;
  for (int i = 0; i < 8; i++) s_pass[i] = kPassChars[esp_random() % charCount];
  s_pass[8] = '\0';
  for (int i = 0; i < 6; i++) s_code[i] = (char)('0' + (esp_random() % 10));
  s_code[6] = '\0';
  s_imported = 0;
  s_needReload = false;

  // Drop BLE before AP startup so 2.4 GHz TX spikes never brown out battery power.
  s_bleWasOn = settings.bleEnabled && hidBleCompiled() && hidBleStarted();
  if (s_bleWasOn) {
    hidBleEnd();
    bleAuthorized = false;
    btConnected = false;
    delay(60);
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(kSsid, s_pass, 1, 0, 1);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  delay(80);
  s_dns.start(53, "*", WiFi.softAPIP());

  s_srv.on("/",       HTTP_GET,  handleRoot);
  s_srv.on("/list",   HTTP_GET,  handleList);
  s_srv.on("/save",   HTTP_POST, handleSave);
  s_srv.on("/edit",   HTTP_POST, handleEdit);
  s_srv.on("/delete", HTTP_POST, handleDelete);
  s_srv.on("/export", HTTP_GET,  handleExport);
  s_srv.onNotFound(handleNotFound);
  s_srv.begin();

  s_active = true;
  s_lastSeenMs = millis();
  Serial.printf("[WIFI] portal up SSID=%s IP=%s\n", kSsid, WiFi.softAPIP().toString().c_str());
}

void wifiPortalStop() {
  if (!s_active) return;
  s_srv.stop();
  s_dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  s_active = false;
  mbedtls_platform_zeroize(s_pass, sizeof(s_pass));
  mbedtls_platform_zeroize(s_code, sizeof(s_code));
  Serial.println("[WIFI] portal stopped");

  if (s_bleWasOn && settings.bleEnabled && hidBleCompiled()) {
    hidBleBegin();
  }
  s_bleWasOn = false;
}

bool wifiPortalLoop() {
  if (!s_active) return false;
  s_dns.processNextRequest();
  s_srv.handleClient();

  bool updated = false;
  if (s_needReload) {
    s_needReload = false;
    dbLoadIndex();
    buildList();
    updated = true;
  }

  if ((millis() - s_lastSeenMs) > kIdleTimeoutMs) {
    wifiPortalStop();
    updated = true;
  }
  return updated;
}
