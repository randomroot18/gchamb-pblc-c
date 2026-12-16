#!/usr/bin/env python3
from pathlib import Path
import hashlib
import json
import re
import struct
def need(ok, what):
    # Explicit failure (asserts vanish under python -O).
    if not ok:
        raise SystemExit(f'FAIL: {what}')
root = Path(__file__).resolve().parents[1]
b = (root/'build/Shunya.ino.bin').read_bytes()
SIM = (b'SHUNYA_SIM_BUILD_NOT_FOR_RELEASE', b'shunya-chamber-SIM')
need(not any(m in b for m in SIM), 'build/Shunya.ino.bin is a simulator image')
need(b[0] == 0xe9 and len(b) < 1835008, 'b[0] == 0xe9 and len(b) < 1835008')
parts={}
raw=(root/'build/Shunya.ino.partitions.bin').read_bytes()
for offset in range(0,len(raw),32):
    if raw[offset:offset+2]!=b'\xaaP':break
    magic,kind,subtype,address,size,label,flags=struct.unpack_from('<HBBII16sI',raw,offset)
    parts[label.rstrip(b'\0').decode()]=(address,size)
need(parts['app0']==(0x10000,0x1c0000) and parts['app1']==(0x1d0000,0x1c0000), "parts['app0']==(0x10000,0x1c0000) and parts['app1']==(0x1d0000,0x1c0000)")
need(parts['nvs']==(0x9000,0x5000) and parts['otadata']==(0xe000,0x2000), "parts['nvs']==(0x9000,0x5000) and parts['otadata']==(0xe000,0x2000)")
version=re.search(r'#define FW_VERSION "([0-9.]+)"',(root/'Shunya/config.h').read_text()).group(1)
need(f'SHUNYA_IMAGE:shunya-chamber:{version}:END'.encode() in b, "f'SHUNYA_IMAGE:shunya-chamber:{version}:END'.encode() in b")
stable=json.loads((root.parent/'firmware/stable/manifest.json').read_text())
need(stable['version']==version and stable['device_family']=='shunya-chamber', "stable['version']==version and stable['device_family']=='shunya-chamber'")
need(stable['url'].endswith(f'/firmware/stable/{version}/Shunya.ino.bin') and '@' not in stable['url'], "stable['url'].endswith(f'/firmware/stable/{version}/Shunya.ino.bin') and '@' not in stable['url']")
need(stable['sha256']==hashlib.sha256(b).hexdigest(), "stable['sha256']==hashlib.sha256(b).hexdigest()")
need((root.parent/f'firmware/stable/{version}/Shunya.ino.bin').read_bytes()==b, "(root.parent/f'firmware/stable/{version}/Shunya.ino.bin').read_bytes()==b")
for served in (root.parent/'firmware').rglob('*.bin'):
    need(not any(m in served.read_bytes() for m in SIM), f'{served} is a simulator image')
need(len((root.parent/'firmware/stable/manifest.json').read_bytes())<=4096, "len((root.parent/'firmware/stable/manifest.json').read_bytes())<=4096")
for name in ['web_ui.h','tft_ui.h']:
    need(not re.search(r'ujjain|gurgaon|ujjain pilot', (root/'Shunya'/name).read_text(), re.I), "not re.search(r'ujjain|gurgaon|ujjain pilot', (root/'Shunya'/name).read_text(), re.I)")
need(not re.search(r'ujjain|gurgaon', (root/'RELEASE_NOTES.md').read_text(), re.I), "not re.search(r'ujjain|gurgaon', (root/'RELEASE_NOTES.md').read_text(), re.I)")
print(f'PASS: {len(b)}-byte {version} image, partition table, identity marker, manifest hash/URL ({stable["url"]})')
