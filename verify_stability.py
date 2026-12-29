#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Check actual RP2350 ELF stack layout and RAM-only core1 parking path."""
import re, subprocess, sys
nm,objdump,elf=sys.argv[1:]
syms=subprocess.check_output([nm,'-C','--defined-only',elf],text=True)
def addr(name):
    m=re.search(r'^([0-9a-f]+)\s+\w\s+'+re.escape(name)+r'$',syms,re.M)
    if not m: raise SystemExit('Missing symbol '+name)
    return int(m[1],16)
bottom,top,heap=map(addr,['__StackBottom','__StackTop','__HeapLimit'])
assert bottom==heap==0x2007e000 and top==0x20080000 and top-bottom==8192,(bottom,top,heap)
park=addr('flash_park_core1()');assert 0x20000000<=park<bottom,hex(park)
dis=subprocess.check_output([objdump,'-d','-C',elf],text=True)
body=re.search(r'^[0-9a-f]+ <flash_park_core1\(\)>:\n([\s\S]*?)(?=\n[0-9a-f]+ <)',dis,re.M)[1]
# In the pinned ARM toolchain the CAS uses an inline release-exclusive store.
# Once acknowledged (and until return) the path has no calls; only RAM
# atomic loads, local branches, restoring IRQs and RAM stores.
ack=re.search(r'\bstlex\b',body);assert ack,'No inline atomic park acknowledgement'
assert not re.search(r'\bblx?(?:\.w)?\s',body[ack.end():]),'Parked path calls other code'
assert re.search(r'\bmsr\s+MSPLIM',dis,re.I),'Core0 stack limit missing'
assert not re.search(r'\b(?:low_power_pstate|pico_low_power|low_power_resume)',syms),'POWMAN scratch used by linked low-power support'
# Check the linked addresses, not just the source declaration. Each DMA
# write ring must be exactly 4096 bytes, naturally aligned and wholly in SRAM.
sized=subprocess.check_output([nm,'-C','-S','--defined-only',elf],text=True)
def object_info(name):
    m=re.search(r'^([0-9a-f]+)\s+([0-9a-f]+)\s+\w\s+'+re.escape(name)+r'$',sized,re.M)
    assert m, name
    return int(m[1],16),int(m[2],16)
samples,sample_size=object_info('samples')
decode,decode_size=object_info('decode_samples')
assert samples%4096==0 and sample_size==8192 and 0x20000000<=samples<samples+sample_size<=bottom
assert decode_size==4096 and 0x20000000<=decode<decode+decode_size<=bottom
assert decode+decode_size<=samples or samples+sample_size<=decode
print(f'Verified: DMA rings 0x{samples:08x}, 0x{samples+4096:08x} (4096 B each), isolated decoder copy 0x{decode:08x}.')
print(f'Verified: core0 stack 0x{bottom:08x}–0x{top:08x} (8192 B), separate from heap; MSPLIM guard; RAM-only park wait at 0x{park:08x}; no linked low-power scratch owner.')

# Verify the retained data is actually outside startup's BSS and .data
# initialization ranges, and the NOLOAD output section has no file contents.
rows,rows_size=object_info('history_rows')
checkpoint,checkpoint_size=object_info('history_checkpoint')
assert rows%8==0 and rows_size==4608*64 and checkpoint_size==56
bss_start,bss_end=map(addr,['__bss_start__','__bss_end__'])
assert rows+rows_size<=bss_start and checkpoint+checkpoint_size<=bss_start
assert rows+rows_size<=checkpoint or checkpoint+checkpoint_size<=rows
sections=subprocess.check_output([objdump,'-h',elf],text=True)
m=re.search(r'^\s*\d+\s+\.uninitialized_data\s+([0-9a-f]+)\s+([0-9a-f]+).*\n([^\n]*)',sections,re.M)
assert m and 'ALLOC' in m[3] and 'LOAD' not in m[3] and 'CONTENTS' not in m[3]
size,base=int(m[1],16),int(m[2],16)
assert base<=rows<rows+rows_size<=base+size
assert base<=checkpoint<checkpoint+checkpoint_size<=base+size
heap_start=addr('__end__')
assert heap-heap_start>=80*1024,(heap_start,heap)
assert rows+rows_size<=samples or samples+sample_size<=rows
print(f'Verified: 4608 retained 64-byte rows at 0x{rows:08x}, checkpoint 0x{checkpoint:08x}, NOLOAD (outside initialized sections); {heap-heap_start} bytes linker heap before runtime allocations.')
