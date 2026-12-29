# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Decode the PC/LR values of a saved diag response using this exact ELF."""
import json,sys,subprocess,shutil,pathlib
root=pathlib.Path(__file__).resolve().parent
tool=shutil.which("arm-none-eabi-addr2line") or next((root/".toolchain").rglob("arm-none-eabi-addr2line"),None)
if not tool:raise SystemExit("arm-none-eabi-addr2line fehlt, unter Debian im Paket binutils-arm-none-eabi")
data=json.loads(pathlib.Path(sys.argv[1]).read_text())
if data.get("firmware")!="1.0.0":raise SystemExit("Falsche Firmwareversion")
found=False
for run in ("previous","current"):
    entry=data.get(run) or {}
    for key in ("pc","lr","sample_pc","sample_lr"):
        if not entry.get("fault_valid" if key in ("pc","lr") else "sample_age_ms"):continue
        addr=entry.get(key,0)&~1
        if not addr:continue
        found=True
        print(run,key,hex(addr),flush=True)
        subprocess.run([tool,"-fCi","-e",root/"firmware/OpenAlphaReader.elf",hex(addr)],check=True)
if not found:print("Kein auswertbarer Prozessor-Schnappschuss. Bitte route, call und reset.previous_runtime prüfen.")
