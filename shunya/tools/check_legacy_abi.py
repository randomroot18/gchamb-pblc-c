#!/usr/bin/env python3
"""Compare actual old/new persisted structures; takes the original sketch folder."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
p=argparse.ArgumentParser()
p.add_argument('original_sketch', type=Path)
a=p.parse_args()
root=Path(__file__).resolve().parents[1]
old=a.original_sketch.resolve()
runtime=(old/'runtime.h').read_text()
system=runtime[runtime.index('struct SystemConfig {'):runtime.index('struct Snapshot')]
climate_fields='temperature_target temperature_band top_margin humidity_target humidity_band post_heat_sec post_mist_sec hum_max_sec mist_period_min mist_duration_sec fae_period_min fae_duration_sec high_rh preheat_rh purge_max_sec purge_cooldown_sec heater humidifier mist exhaust top_t_offset top_rh_offset bottom_t_offset bottom_rh_offset humidity_reducer'.split()
system_fields='name ssid password otaUrl remoteUrl token otaMin remoteSec remoteEnabled'.split()
main='int main(){chamber::Config c;SystemConfig s;std::cout<<sizeof(c)<<","<<sizeof(s);'
for n in climate_fields:main+=f' std::cout<<","<<(reinterpret_cast<char*>(&c.{n})-reinterpret_cast<char*>(&c));'
for n in system_fields:main+=f' std::cout<<","<<(reinterpret_cast<char*>(&s.{n})-reinterpret_cast<char*>(&s));'
main+='}'
outputs=[]
with tempfile.TemporaryDirectory(prefix='shunya-abi-') as tmp:
    tmp=Path(tmp)
    for label, include, header, extra in [('old',old,'control.h',system),('new',root/'Shunya','settings.h','')]:
        source=tmp/f'{label}.cpp';binary=tmp/label
        source.write_text(f'#include <iostream>\n#include "{header}"\n'+extra+main)
        subprocess.run(['c++','-std=c++17','-I',str(include),str(source),'-o',str(binary)],check=True)
        outputs.append([int(x) for x in subprocess.check_output([str(binary)],text=True).split(',')])
assert outputs[0]==outputs[1], (outputs[0],outputs[1])
values=outputs[1]
report={'climate_bytes':values[0],'system_bytes':values[1],'climate_offsets':dict(zip(climate_fields,values[2:2+len(climate_fields)])),'system_offsets':dict(zip(system_fields,values[2+len(climate_fields):])),'matches_original':True}
(root/'tests/legacy_abi.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS: actual original/new blob sizes and every persisted field offset match')
