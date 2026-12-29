#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Seal the RP2350 ARM image with TBYB and version metadata and an integrity hash (no anti-rollback or signature)."""
from pathlib import Path
import re, struct, subprocess, sys
root=Path(__file__).parent
picotool=Path(sys.argv[1]).resolve()
binary=Path(sys.argv[2])
output=Path(sys.argv[3])
output.mkdir(parents=True,exist_ok=True)
data=bytearray(binary.read_bytes())
marker=bytes.fromhex("d3deffff42012110")
hits=[i for i in range(0,min(4096,len(data)-8),4) if data[i:i+8]==marker]
if len(hits)!=1:
    raise SystemExit("Expected exactly one native RP2350 ARM Secure IMAGE_DEF within first 4 KiB")
sp,pc=struct.unpack_from("<II",data)
assert 0x20000000<=sp<=0x20082000 and 0x10000000<pc<0x10200000 and pc&1, "Invalid native vector table"
struct.pack_into("<H",data,hits[0]+6,0x9021) # PICOBIN_IMAGE_TYPE_EXE_TBYB_BITS
v=re.search(r'VERSION\[\]="(\d+)\.(\d+)\.(\d+)"',(root/"OpenAlphaReader/main.cpp").read_text())
assert v
major,minor,patch=map(int,v.groups())
assert 0<=patch<100 and 100*minor+patch<=65535 and major<=65535
trial=binary.with_name("trial.bin")
trial.write_bytes(data)
out_bin=output/"OpenAlphaReader.bin"
def run(*a):
    subprocess.run([str(picotool),*map(str,a)],check=True)
run("seal","--hash",trial,"-o","0x10000000",out_bin,"--major",major,"--minor",100*minor+patch)
assert out_bin.stat().st_size<=2036*1024, "Image too large for A/B slot"
run("uf2","convert",out_bin,output/"OpenAlphaReader.uf2","--family","rp2350-arm-s","--abs-block")
run("partition","create",root/"partitions.json",output/"PartitionTable.uf2","--no-btstack-flash-bank")
for f in ("OpenAlphaReader.bin","OpenAlphaReader.uf2","PartitionTable.uf2"):
    print("\n"+f)
    run("info","-a",output/f)
