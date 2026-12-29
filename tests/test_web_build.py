# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
import gzip, hashlib, re
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'OpenAlphaReader/web.h').read_bytes().split(b'R"OARHTML(',1)[1].rsplit(b')OARHTML"',1)[0]
generated=(root/'OpenAlphaReader/web_generated.h').read_text()
z=bytes(int(x,16) for x in re.findall(r'0x([a-f0-9]{2})(?=[,\n])',generated.split('WEB_GZIP[]',1)[1]))
assert gzip.decompress(z)==src
assert hashlib.sha256(z).hexdigest() in generated and hashlib.sha256(src).hexdigest() in generated
assert len(z)<len(src)*.4
main=(root/'OpenAlphaReader/main.cpp').read_text()
fn=main[main.index('static void root_page'):main.index('static void setup_web')]
assert fn.index('if(!auth())')<fn.index('etag_matches')
assert 'private, no-cache' in fn and 'Vary","Accept-Encoding' in fn and 'setContentLength(length)' in fn
assert 'web.send(304' in fn and 'data,length' in fn
print(f'PASS: exact gzip bytes + representation hashes, auth before 304, explicit response lengths ({len(src)} -> {len(z)} bytes)')
