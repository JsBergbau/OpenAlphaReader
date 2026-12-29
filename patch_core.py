#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Idempotent, version-pinned changes to the project's local Arduino-Pico 6.5.0."""
from pathlib import Path
import sys
core=Path(sys.argv[1])
if core.name!="6.5.0": raise SystemExit("Requires Arduino-Pico 6.5.0")
def replace(path,old,new):
    p=core/path
    s=p.read_text()
    if new in s: return
    if s.count(old)!=1: raise SystemExit(f'Unexpected framework source: {p}')
    p.write_text(s.replace(old,new,1))
replace("include/lwipopts.h","#define LWIP_DHCP                     1", "#define LWIP_DHCP                     1\n#define LWIP_DHCP_GET_NTP_SRV          1\n#define LWIP_DHCP_MAX_NTP_SERVERS       2\n#define SNTP_GET_SERVERS_FROM_DHCP       0")
# DHCP option 42 is handled by the application, not lwIP SNTP. Arduino-Pico
# 6.5.0 wraps the callback at link time but uses the wrong feature guard.
# Enable the existing mutex-protected wrapper whenever DHCP parses NTP servers.
for part in ("functions", "externs", "cases", "structs", "enums"):
    replace(f"cores/rp2040/lwip-wrappers/wrap_dhcp_{part}.inc",
            "#if LWIP_DHCP && SNTP_GET_SERVERS_FROM_DHCP",
            "#if LWIP_DHCP && LWIP_DHCP_GET_NTP_SRV")
# Capture actual accepted SNTP time updates, even when the clock is already valid.
# Validate the sender address/port; leave the standard SNTP request/retry engine.
replace("include/lwipopts.h",
        "#define SNTP_SET_SYSTEM_TIME_US(sec, us)  __setSystemTime(sec, us)",
        "extern void oar_sntp_set_time(unsigned long long sec, unsigned long us);\n"
        "#define SNTP_SET_SYSTEM_TIME_US(sec, us)  oar_sntp_set_time(sec, us)\n"
        "#define SNTP_CHECK_RESPONSE              1")
# Keep the framework AP/STA implementation intact. Never rewrite WiFiClass.cpp.
if core.name!="6.5.0":
    raise SystemExit("This release requires the reviewed Arduino-Pico 6.5.0.")
# Protect WPA/open STA joins in two places:
# (1) a null password is legal when joining an open network;
# (2) keep stock join semantics, but bound its otherwise infinite final
#     handshake loop so it cannot starve the watchdog on repeated retries.
p=core/"libraries/lwIP_CYW43/src/utility/CYW43shim.cpp"
s=p.read_text()
raw="strlen(_password), (const uint8_t *)_password"
safe="(_password ? strlen(_password) : 0), (const uint8_t *)_password"
if raw in s:
    if s.count(raw)!=2: raise SystemExit("Unexpected CYW43 password source")
    s=s.replace(raw,safe)
    print("CYW43: protected both open-network join calls")
elif safe in s or "passwordLen = _password ? strlen(_password) : 0" in s:
    print("CYW43: null-password protection already present")
else:
    raise SystemExit("Cannot verify CYW43 null-password protection")
old="                // We're still trying on our last try.  Wait for things to change\n                while (true) {"
new="                // OAR: stock final join wait, limited to a second timeout window.\n                uint32_t final_start = millis();\n                while (millis() - final_start < (unsigned long)_timeout) {"
if new not in s:
    if s.count(old)!=1:
        raise SystemExit("Unexpected CYW43 join source")
    s=s.replace(old,new,1)
if s!=p.read_text():
    p.write_text(s)
# The RP2350 ROM, not the Arduino single-slot copy stub, selects the app.
if len(sys.argv)>2 and sys.argv[2]=="ab":
    p=core/"lib/rp2350/memmap_default.ld"
    s=p.read_text()
    if "    .ota : {" in s:
        start=s.index("    .ota : {")
        end=s.index("    /* The bootrom",start)
        s=s[:start]+s[end:]
        p.write_text(s)
    p=core/"platform.txt"
    s=p.read_text()
    if '"{runtime.platform.path}/lib/{build.chip}/ota.o"' in s:
        p.write_text(s.replace(' "{runtime.platform.path}/lib/{build.chip}/ota.o"',''))
# BLE TLV is redirected before startup by the application linker wrappers.
# The vendor btstack_flash_bank.cpp stays unchanged.
if "OAR volatile TLV" in (core/"cores/rp2040/sdkoverride/btstack_flash_bank.cpp").read_text():
    raise SystemExit("Reinstall Arduino-Pico 6.5.0: old TLV patch detected")
# Core0 stack: independent 8 KiB SRAM region outside the heap. Core1 already
# uses an 8 KiB separate heap-backed stack; SDK scratch banks stay available.
if len(sys.argv)>2 and sys.argv[2]=="ab":
    replace("lib/rp2350/memmap_default.ld", "RAM(rwx) : ORIGIN =  0x20000000, LENGTH = __RAM_LENGTH__", "RAM(rwx) : ORIGIN =  0x20000000, LENGTH = __RAM_LENGTH__ - 8k\n    OAR_STACK(rwx) : ORIGIN = 0x2007e000, LENGTH = 8k")
    replace("lib/rp2350/memmap_default.ld", "KEEP(*(.stack*))\n    } > SCRATCH_Y", "KEEP(*(.stack*))\n        . = ORIGIN(OAR_STACK) + LENGTH(OAR_STACK);\n    } > OAR_STACK")
    replace("lib/rp2350/memmap_default.ld", "__StackTop = ORIGIN(SCRATCH_Y) + LENGTH(SCRATCH_Y);", "__StackTop = ORIGIN(OAR_STACK) + LENGTH(OAR_STACK);")
    replace("lib/rp2350/memmap_default.ld", "__StackBottom = __StackTop - SIZEOF(.stack_dummy);", "__StackBottom = ORIGIN(OAR_STACK);\n    ASSERT(__StackLimit == ORIGIN(OAR_STACK), \"OAR stack/heap layout mismatch\")")
