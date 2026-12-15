#!/usr/bin/env python3
"""Stage an OTA release into the repository's served path. Never pushes.

  python3 tools/package_release.py --branch dev    # bench test: bench unit's OTA URL points at .../dev/...
  python3 tools/package_release.py --branch main   # field release: what installed 1.0.5 units poll

The 1.0.5 updater reads https://raw.githubusercontent.com/randomroot18/gchamb-pblc-c/main/firmware/stable/manifest.json
(no redirects, Content-Length, <=4096 B, family shunya-chamber, numeric X.Y.Z newer, image <1,835,008 B with marker).
"""
from pathlib import Path
import argparse, hashlib, json, re, shutil, subprocess, sys
root = Path(__file__).resolve().parents[1]          # shunya/
repo = root.parent                                   # repository root (served by raw.githubusercontent.com)
ap = argparse.ArgumentParser()
ap.add_argument('--branch', required=True, choices=['dev', 'main'])
a = ap.parse_args()
version = re.search(r'#define FW_VERSION "([0-9.]+)"', (root/'Shunya/config.h').read_text()).group(1)
binary = root/'build/Shunya.ino.bin'
if not binary.exists():
    raise SystemExit('Compile first (./build.sh)')
if any(m in binary.read_bytes() for m in (b'SHUNYA_SIM_BUILD_NOT_FOR_RELEASE', b'shunya-chamber-SIM')):
    raise SystemExit('build/Shunya.ino.bin is a SIMULATOR image. Rebuild with ./build.sh before staging.')
dest = repo/f'firmware/stable/{version}/Shunya.ino.bin'
dest.parent.mkdir(parents=True, exist_ok=True)
shutil.copy2(binary, dest)
url = f'https://raw.githubusercontent.com/randomroot18/gchamb-pblc-c/{a.branch}/firmware/stable/{version}/Shunya.ino.bin'
subprocess.run([sys.executable, str(root/'make_manifest.py'), str(dest), '--url', url, '--version', version,
                '--output', str(repo/'firmware/stable/manifest.json')], check=True)
b = binary.read_bytes()
(root/'RELEASE_GATE.json').write_text(json.dumps({
    'version': version, 'branch': a.branch, 'application_bytes': len(b),
    'application_sha256': hashlib.sha256(b).hexdigest(),
    'bench_flash': 'PENDING', 'bench_ota_105_to_106_via_dev': 'PENDING', 'rollback_forced_failure': 'PENDING',
}, indent=2)+'\n')
print(f'Staged {version} for {a.branch}: {dest.relative_to(repo)} + firmware/stable/manifest.json. Commit with git add -f (bins are gitignored).')
