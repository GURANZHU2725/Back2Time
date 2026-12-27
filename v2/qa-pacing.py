"""Align a private render client's completion times with portable OBS log entries."""
import csv
import json
import statistics as stats
import sys
import math
from pathlib import Path

folder = Path(sys.argv[1])
log = next((folder / 'config/obs-studio/logs').glob('*.txt')).read_text(encoding='utf-8-sig').splitlines()
with (folder / 'bin/64bit/pacing.csv').open() as file:
    samples = [[float(v) for v in row] for row in list(csv.reader(file))[1:]]

def times(fragment):
    for line in log:
        if fragment in line:
            h, m, s = line[:12].split(':')
            yield int(h)*3600000+int(m)*60000+float(s)*1000

def pct(values, rank):
    return sorted(values)[math.ceil(rank*.01*len(values))-1]

rows = []
for t, ready in zip(times('Target detected. Requesting recording.'), times('Plugin recording started.'), strict=True):
    baseline = [s[1] for s in samples if -1450 <= s[0]-t <= -150]
    clips = [s for s in samples if -25 <= s[0]-t <= 550]
    during = [s[1] for s in clips]
    rows.append(dict(start_ms=round(ready-t,2), before_p95=pct(baseline,95), during_p95=pct(during,95),
                     before_p99=pct(baseline,99), during_p99=pct(during,99),
                     worst=max(during), draw_max=max(s[2] for s in clips),
                     afterburner_gpu=max(s[3] for s in clips), afterburner_vid=max(s[4] for s in samples if 0 <= s[0]-t <= 2500)))
median = {k:round(stats.median(r[k] for r in rows),3) for k in rows[0]}
print('Trial:', rows)
print('Median:', median)
print('Peak MAHM GPU, VID:', max(s[3] for s in samples), max(s[4] for s in samples))
(folder/'measures.json').write_text(json.dumps(dict(samples=len(samples), runs=rows,median=median),indent=2))
