"""Place the embedded effects at the UI test's logged playback frames and levels."""
from pathlib import Path
from array import array
import subprocess
import wave

root = Path("build/visual-qa")
frames = root / "bin/64bit"
clips = []
for name in ("press", "select", "off", "error"):
    raw = subprocess.check_output(["ffmpeg.exe", "-v", "error", "-f", "mulaw", "-ar", "24000",
                                   "-ac", "1", "-i", f"v2/sounds/{name}.ulaw", "-f", "s16le", "-"])
    clips.append(array("h", raw))
# Ignore the test driver's close click after the last image has been grabbed.
events = [line for line in (frames / "fx.tsv").read_text().splitlines() if int(line.split()[0]) < 401]
mix = [0] * (402 * 800)
played = set()
for row in events:
    frame, index, level = map(int, row.split())
    played.add(index)
    for i, sample in enumerate(clips[index], frame * 800):
        if i < len(mix):
            mix[i] += round(sample * level / 100)
if played != {0, 1, 2, 3} or max(map(abs, mix)) >= 32767:
    raise ValueError("Incomplete cue preview or clipping")
with wave.open(str(root / "feedback.wav"), "wb") as w:
    w.setparams((1, 2, 24000, 0, "NONE", ""))
    w.writeframes(array("h", mix).tobytes())
print("PASS", len(events), "button events, all four original sound effects")
