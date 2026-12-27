"""Synthetic PQ luma steps, no camera, monitor or sound input. Read back decoded luma."""
import json
import subprocess
import sys
from pathlib import Path

w, h = 960, 540
luminance = [0, 10, 45, 80, 120, 203, 300, 400, 650, 1000]
def pq(nits):
    x = (nits / 10000) ** (2610 / 16384)
    return round(64 + 876 * ((3424/4096 + (2413/128)*x)/(1+(2392/128)*x))**(2523/32))

def generate():
    row = b''.join(pq(n).to_bytes(2,'little')*(w//len(luminance)) for n in luminance)
    raw = row*h + (512).to_bytes(2, 'little')*(w*h//2)
    dest=Path("build/obj/hdr-chart.mkv")
    subprocess.run(["ffmpeg.exe","-loglevel","error","-y","-f","rawvideo","-pixel_format","yuv420p10le","-video_size",f"{w}x{h}","-framerate","30","-i","pipe:0",
        "-vf","loop=loop=239:size=1:start=0","-c:v","libx265","-pix_fmt","yuv420p10le","-preset","ultrafast","-x265-params","lossless=1:repeat-headers=1:log-level=error:pools=4:colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:range=limited",
        "-bsf:v","hevc_metadata=colour_primaries=9:transfer_characteristics=16:matrix_coefficients=9:video_full_range_flag=0","-color_primaries","bt2020","-color_trc","smpte2084","-colorspace","bt2020nc","-color_range","tv",str(dest)],input=raw,check=True)
    # Match the bitstream and container tags explicitly. Some FFmpeg builds
    # omit the transfer and primaries in a Matroska track despite the HEVC VUI.
    target=dest.with_suffix(".mp4")
    subprocess.run(["ffmpeg.exe","-loglevel","error","-y","-i",str(dest),"-c","copy","-tag:v","hvc1","-color_primaries","bt2020","-color_trc","smpte2084","-colorspace","bt2020nc","-movflags","write_colr",str(target)],check=True)
    dest=target
    meta = subprocess.check_output(["ffprobe.exe","-loglevel","error","-show_entries","stream=color_transfer,color_primaries,color_space","-of","compact",str(dest)])
    assert all(t in meta for t in (b"smpte2084",b"bt2020nc",b"color_primaries=bt2020")),meta
    print("Reference nits",luminance)
    print("Reference Y10",list(map(pq,luminance)))
    print("Decoded Y10",measure(dest))

def measure(path, second=0.8):
    data=json.loads(subprocess.check_output(["ffprobe.exe","-loglevel","error","-select_streams","v","-show_entries","stream=pix_fmt,width,height,color_transfer","-of","json",str(path)]))['streams'][0]
    width, height = data["width"], data["height"]
    depth=2 if '10' in data['pix_fmt'] else 1
    raw=subprocess.check_output(["ffmpeg.exe","-loglevel","error","-ss",str(second),"-i",str(path),"-map","0:v:0","-frames:v","1","-pix_fmt",data["pix_fmt"],"-f","rawvideo","pipe:1"])
    assert len(raw)>=width*height*depth
    def y(x):
        off=(width*(height//2)+x)*depth
        return int.from_bytes(raw[off:off+depth],"little")
    levels=[y(int(width*(i+.5)/len(luminance))) for i in range(len(luminance))]
    assert all(a<=b for a,b in zip(levels,levels[1:])),levels
    assert len(set(levels))>=8 and levels[0]<=17*depth**2 and levels[-1]>145*depth**2,levels
    return levels

def follow(path, mode):
    before, after = measure(path), measure(path, 11.0)
    print(f"Decoded {mode} Y8", before, "->", after)
    # Real two-track NVENC recording of the PQ steps. Sample the 203-nit
    # patch as a reference and check that eight non-black steps move together.
    expected = {"auto": (152, 174), "manual": (180, 180),
                "custom": (174, 174), "external": (152, 164)}[mode]
    assert all(abs(y[5]-ref) <= 3 for y, ref in zip((before, after), expected)), expected
    if expected[0] != expected[1]:
        assert sum(b > a + 3 for a, b in zip(before, after)) >= 8
    else:
        assert max(abs(a-b) for a, b in zip(before, after)) <= 2
    print("PASS verified recorded luminance before and after the change")

if __name__=="__main__":
    if sys.argv[1]=="generate":generate()
    elif sys.argv[1]=="follow":follow(Path(sys.argv[2]),sys.argv[3])
    else:print("Y samples",measure(Path(sys.argv[2])))
