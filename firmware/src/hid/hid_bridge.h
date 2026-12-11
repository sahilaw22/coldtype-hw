// Separate USBHIDKeyboard and BleKeyboard into isolated C++ units to avoid KEY_* and KeyReport macro collisions.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void hidUsbBegin();
void hidUsbPrint(const char *s);
void hidUsbQuickFill(const char *user, const char *pass);
void hidUsbReturn();
void hidUsbSetAndroidFix(int on);
int  hidUsbMounted();
int  hidUsbCompiled();

void hidBleBegin();
void hidBleEnd();
void hidBlePrint(const char *s);
void hidBleQuickFill(const char *user, const char *pass);
void hidBleReturn();
void hidBleSetAndroidFix(int on);
int  hidBleConnected();
int  hidBleStarted();
int  hidBleCompiled();
void hidBleSettleReset();
int  hidBleCapturePeer(char *ota, int otaN, char *id, int idN,
                       int *type, int *bonded);
void hidBleTuneCached();
void hidBleDisconnectCached();
void hidBleDisconnectPeer();
void hidBleForgetOne(const char *addr, int type);
void hidBleForget();

#ifdef __cplusplus
}
#endif
