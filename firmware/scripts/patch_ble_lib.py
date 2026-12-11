Import("env")
import os
import re

def patch_ble_keyboard(source=None, target=None, env=None):
    libdeps_root = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"))
    if not os.path.isdir(libdeps_root):
        return

    ble_dir = None
    for name in os.listdir(libdeps_root):
        cand = os.path.join(libdeps_root, name)
        if os.path.isdir(cand) and os.path.isfile(os.path.join(cand, "BleKeyboard.h")):
            ble_dir = cand
            break

    if not ble_dir:
        return

    hdr_path = os.path.join(ble_dir, "BleKeyboard.h")
    src_path = os.path.join(ble_dir, "BleKeyboard.cpp")

    with open(hdr_path, "r", encoding="utf-8", errors="ignore") as f:
        hdr = f.read()

    if not re.search(r"^\s*#define\s+USE_NIMBLE\b", hdr, re.M):
        if re.search(r"^\s*//\s*#define\s+USE_NIMBLE\b", hdr, re.M):
            hdr = re.sub(r"^\s*//\s*#define\s+USE_NIMBLE\b", "#define USE_NIMBLE", hdr, flags=re.M)
        else:
            hdr = "#define USE_NIMBLE\n" + hdr
        with open(hdr_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(hdr)
        print("[patch_ble_lib] Enabled USE_NIMBLE in BleKeyboard.h")

    if os.path.isfile(src_path):
        with open(src_path, "r", encoding="utf-8", errors="ignore") as f:
            src = f.read()
        new_src = src.replace("setSecurityAuth(true, true, true)", "setSecurityAuth(true, false, true)")
        new_src = new_src.replace("hidInfo(0x00, 0x01)", "hidInfo(0x00, 0x03)")
        if new_src != src:
            with open(src_path, "w", encoding="utf-8", newline="\n") as f:
                f.write(new_src)
            print("[patch_ble_lib] Applied Just-Works auth & RemoteWake flags in BleKeyboard.cpp")
        else:
            print("[patch_ble_lib] BleKeyboard.h/.cpp verified (USE_NIMBLE + Just-Works + RemoteWake)")

patch_ble_keyboard(env=env)
