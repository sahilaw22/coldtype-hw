#define HID_BLE_ENABLE 1

#include <Arduino.h>
#include "hid_bridge.h"

#if HID_BLE_ENABLE
  #include <BleKeyboard.h>
  #include <NimBLEDevice.h>

  static BleKeyboard kb("ColdType", "ColdType", 100);
  static bool everStarted = false;
  static bool active = false;
  static bool androidFix = false;
  static bool everConn = false;
  static uint16_t s_peerHandle = 0xFFFF;
  static bool s_peerHandleValid = false;

  // Single-report release() plus 120 ms gap prevents NimBLE TX queue drops.
  static const uint16_t kHoldMs = 40;
  static const uint16_t kGapMs = 120;
  static const uint16_t kFirstSettleMs = 240;

  static void bleTypeStr(const char *s) {
    if (!s) return;
    for (const char *p = s; *p; p++) {
      char c = *p;
      if ((uint8_t)c >= 128) continue;
      if (androidFix && (c == '@' || c == '"')) {
        kb.press(KEY_LEFT_SHIFT);
        kb.press(c == '@' ? '\'' : '2');
        delay(kHoldMs);
        kb.release(c == '@' ? '\'' : '2');
        kb.release(KEY_LEFT_SHIFT);
      } else {
        kb.press((uint8_t)c);
        delay(kHoldMs);
        kb.release((uint8_t)c);
      }
      delay(kGapMs);
    }
  }

  static void bleRawKey(uint8_t k) {
    kb.press(k);
    delay(kHoldMs);
    kb.release(k);
    delay(kGapMs);
  }

  static void bleWaitSettle() {
    delay(everConn ? 60 : kFirstSettleMs);
    everConn = true;
    kb.releaseAll();
    delay(kGapMs);
  }

  static void disconnectAllPeers(uint32_t waitMs) {
    NimBLEServer *srv = NimBLEDevice::getServer();
    if (!srv) return;
    std::vector<uint16_t> peers = srv->getPeerDevices();
    for (uint16_t id : peers) srv->disconnect(id);
    if (!peers.empty()) delay(waitMs);
  }
#endif

extern "C" {

void hidBleBegin() {
#if HID_BLE_ENABLE
  // BleKeyboard::begin() must run once per boot to avoid duplicate HID services.
  if (!everStarted) {
    kb.setDelay(5);
    kb.begin();
    everStarted = true;
    active = true;
  } else if (!active) {
    NimBLEDevice::getAdvertising()->start();
    active = true;
  }
#endif
}

void hidBleEnd() {
#if HID_BLE_ENABLE
  everConn = false;
  s_peerHandleValid = false;
  if (!everStarted || !active) {
    active = false;
    return;
  }
  disconnectAllPeers(300);
  NimBLEDevice::getAdvertising()->stop();
  active = false;
#endif
}

void hidBlePrint(const char *s) {
#if HID_BLE_ENABLE
  if (!s) return;
  if (!active) {
    hidBleBegin();
    delay(400);
  }
  if (!kb.isConnected()) return;
  bleWaitSettle();
  bleTypeStr(s);
  kb.releaseAll();
#else
  (void)s;
#endif
}

void hidBleQuickFill(const char *user, const char *pass) {
#if HID_BLE_ENABLE
  if (!active || !kb.isConnected()) return;
  bleWaitSettle();
  bleTypeStr(user);
  bleRawKey(KEY_TAB);
  bleTypeStr(pass);
  bleRawKey(KEY_RETURN);
  kb.releaseAll();
#else
  (void)user;
  (void)pass;
#endif
}

void hidBleReturn() {
#if HID_BLE_ENABLE
  if (!active || !kb.isConnected()) return;
  bleRawKey(KEY_RETURN);
#endif
}

void hidBleSetAndroidFix(int on) {
#if HID_BLE_ENABLE
  androidFix = (on != 0);
#else
  (void)on;
#endif
}

int hidBleConnected() {
#if HID_BLE_ENABLE
  return (everStarted && active && kb.isConnected()) ? 1 : 0;
#else
  return 0;
#endif
}

int hidBleStarted() {
#if HID_BLE_ENABLE
  return active ? 1 : 0;
#else
  return 0;
#endif
}

int hidBleCompiled() { return HID_BLE_ENABLE; }

void hidBleSettleReset() {
#if HID_BLE_ENABLE
  everConn = false;
  s_peerHandleValid = false;
#endif
}

int hidBleCapturePeer(char *ota, int otaN, char *id, int idN,
                      int *type, int *bonded) {
  if (ota && otaN > 0) ota[0] = '\0';
  if (id && idN > 0) id[0] = '\0';
  if (type) *type = 0;
  if (bonded) *bonded = 0;
#if HID_BLE_ENABLE
  if (!everStarted || !active || !kb.isConnected()) return 0;
  NimBLEServer *srv = NimBLEDevice::getServer();
  if (!srv) return 0;
  std::vector<uint16_t> peers = srv->getPeerDevices();
  if (peers.empty()) return 0;

  s_peerHandle = peers[0];
  s_peerHandleValid = true;
  NimBLEConnInfo ci = srv->getPeerIDInfo(peers[0]);
  NimBLEAddress oa = ci.getAddress();
  NimBLEAddress ia = ci.getIdAddress();

  if (ota && otaN > 0) {
    strncpy(ota, oa.toString().c_str(), otaN - 1);
    ota[otaN - 1] = '\0';
  }
  if (id && idN > 0) {
    strncpy(id, ia.toString().c_str(), idN - 1);
    id[idN - 1] = '\0';
  }
  if (type) *type = (int)ia.getType();
  if (bonded) *bonded = ci.isBonded() ? 1 : 0;
  return 1;
#else
  return 0;
#endif
}

void hidBleTuneCached() {
#if HID_BLE_ENABLE
  if (!s_peerHandleValid || !kb.isConnected()) return;
  NimBLEServer *srv = NimBLEDevice::getServer();
  // 15-30 ms interval and 5 s timeout meets Apple accessory timing limits.
  if (srv) srv->updateConnParams(s_peerHandle, 12, 24, 0, 500);
#endif
}

void hidBleDisconnectCached() {
#if HID_BLE_ENABLE
  if (!s_peerHandleValid) return;
  NimBLEServer *srv = NimBLEDevice::getServer();
  if (srv) srv->disconnect(s_peerHandle);
  s_peerHandleValid = false;
#endif
}

void hidBleDisconnectPeer() {
#if HID_BLE_ENABLE
  if (!everStarted || !active) return;
  disconnectAllPeers(200);
  everConn = false;
  s_peerHandleValid = false;
#endif
}

void hidBleForgetOne(const char *addr, int type) {
#if HID_BLE_ENABLE
  if (!addr || !addr[0]) return;
  NimBLEDevice::deleteBond(NimBLEAddress(std::string(addr), (uint8_t)type));
#else
  (void)addr;
  (void)type;
#endif
}

void hidBleForget() {
#if HID_BLE_ENABLE
  NimBLEDevice::deleteAllBonds();
  everConn = false;
  s_peerHandleValid = false;
#endif
}

}
