#!/usr/bin/env python3
"""Stage candidates locally. This script never publishes or edits a remote manifest."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import sys
root = Path(__file__).resolve().parents[1]
binary = root / 'build/Shunya.ino.bin'
if not binary.exists():
    raise SystemExit('Compile before staging release candidates')
dest = root / 'firmware/stable/1.0.5/Shunya.ino.bin'
dest.parent.mkdir(parents=True, exist_ok=True)
shutil.copy2(binary, dest)
url = 'https://raw.githubusercontent.com/randomroot18/gchamb-pblc-c/main/firmware/stable/1.0.5/Shunya.ino.bin'
for channel, extra in [('stable', []), ('ujjain', ['--legacy-bridge'])]:
    subprocess.run([sys.executable, str(root/'make_manifest.py'), str(dest), '--url', url, '--output', str(root/f'firmware/{channel}/manifest.json'), *extra], check=True)
rows = []
for folder in ['build', 'firmware', 'Shunya/src/qrcode']:
    for p in sorted((root/folder).rglob('*')):
        if p.is_file():
            rows.append(f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(root)}')
(root/'SHA256SUMS.txt').write_text('\n'.join(rows)+'\n')
(root/'RELEASE_GATE.json').write_text(json.dumps({
    'version': '1.0.5', 'published': False, 'field_release_approved': False,
    'application_bytes': binary.stat().st_size,
    'application_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
    'hardware_tests': 'NOT RUN - physical device required',
    'runtime_heap_above_100000': 'UNVERIFIED',
    'ota_104_to_105_real_settings': 'UNVERIFIED',
    'rtc_brownout_retention': 'UNVERIFIED'
}, indent=2)+'\n')
print('Local release candidates staged. Bench approval is still required before publication.')
