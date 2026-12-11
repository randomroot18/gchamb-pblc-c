#!/usr/bin/env python3
from pathlib import Path
import hashlib
import json
import re
import struct
root = Path(__file__).resolve().parents[1]
b = (root/'build/Shunya.ino.bin').read_bytes()
assert b[0] == 0xe9 and len(b) < 1835008
parts={}
raw=(root/'build/Shunya.ino.partitions.bin').read_bytes()
for offset in range(0,len(raw),32):
    if raw[offset:offset+2]!=b'\xaaP':break
    magic,kind,subtype,address,size,label,flags=struct.unpack_from('<HBBII16sI',raw,offset)
    parts[label.rstrip(b'\0').decode()]=(address,size)
assert parts['app0']==(0x10000,0x1c0000) and parts['app1']==(0x1d0000,0x1c0000)
assert parts['nvs']==(0x9000,0x5000) and parts['otadata']==(0xe000,0x2000)
assert b'SHUNYA_IMAGE:shunya-chamber:1.0.5:END' in b
assert b'SHUNYA_IMAGE:shunya-ujjain-chamber:1.0.5:END' in b
stable=json.loads((root/'firmware/stable/manifest.json').read_text())
bridge=json.loads((root/'firmware/ujjain/manifest.json').read_text())
assert stable['version']==bridge['version']=='1.0.5'
assert stable['url']==bridge['url'] and '/firmware/stable/1.0.5/Shunya.ino.bin' in stable['url']
assert stable['sha256']==bridge['sha256']==hashlib.sha256(b).hexdigest()
assert (root/'firmware/stable/1.0.5/Shunya.ino.bin').read_bytes()==b
assert stable['device_family']=='shunya-chamber' and bridge['device_family']=='shunya-ujjain-chamber'
for name in ['web_ui.h','tft_ui.h']:
    assert not re.search(r'ujjain|gurgaon|ujjain pilot', (root/'Shunya'/name).read_text(), re.I)
assert not re.search(r'ujjain|gurgaon', (root/'RELEASE_NOTES.md').read_text(), re.I)
assert not json.loads((root/'RELEASE_GATE.json').read_text())['published']
print(f'PASS: {len(b)}-byte image, both OTA identities, identical manifest hashes, neutral UI/notes, publication gate')
