#!/usr/bin/env python3
"""Generate an unpublished manifest from the exact release application image."""
import argparse
import hashlib
import json
import re
from pathlib import Path
p = argparse.ArgumentParser()
p.add_argument('binary', type=Path)
p.add_argument('--url', required=True)
p.add_argument('--version', required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--legacy-bridge', action='store_true')
a = p.parse_args()
if not a.url.startswith('https://') or any(x in a.url for x in '\r\n@'):
    p.error('Use a direct HTTPS URL')
if not re.fullmatch(r'\d+\.\d+\.\d+', a.version):
    p.error('Use a location-free numeric version')
if a.legacy_bridge and a.version != '1.0.5':
    p.error('The bridge is permanently limited to version 1.0.5')
family = 'shunya-ujjain-chamber' if a.legacy_bridge else 'shunya-chamber'
b = a.binary.read_bytes()
if any(m in b for m in (b'SHUNYA_SIM_BUILD_NOT_FOR_RELEASE', b'shunya-chamber-SIM')):
    p.error('This is a bench SIMULATOR image (build_sim.sh). It can never be released.')
if not b or len(b) >= 1835008 or b[0] != 0xe9:
    p.error('Not an ESP application image strictly below the OTA size limit')
marker = f'SHUNYA_IMAGE:{family}:{a.version}:END'.encode()
if marker not in b:
    p.error('Embedded image family/version does not match manifest')
data = {'version': a.version, 'url': a.url, 'sha256': hashlib.sha256(b).hexdigest(), 'device_family': family}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(data, indent=2) + '\n')
print(f'{a.output.name}: {len(b)} bytes; SHA-256 {data["sha256"]}')
