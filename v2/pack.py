"""Pack the DLL with the same Windows Compression API as the installer."""
from pathlib import Path
import sys
from ctypes import WinDLL, c_void_p, c_size_t, c_uint32, POINTER, byref, create_string_buffer, WinError, get_last_error

cab = WinDLL("cabinet", use_last_error=True)
cab.CreateCompressor.argtypes = (c_uint32, c_void_p, POINTER(c_void_p))
cab.Compress.argtypes = (c_void_p, c_void_p, c_size_t, c_void_p, c_size_t, POINTER(c_size_t))
cab.CloseCompressor.argtypes = (c_void_p,)

def pack(source: Path, target: Path):
    raw = source.read_bytes()
    handle = c_void_p()
    if not cab.CreateCompressor(5, None, byref(handle)):  # COMPRESS_ALGORITHM_LZMS
        raise WinError(get_last_error())
    try:
        count = c_size_t()
        cab.Compress(handle, raw, len(raw), None, 0, byref(count))
        if get_last_error() != 122 or not count.value:
            raise WinError(get_last_error())
        buf = create_string_buffer(count.value)
        if not cab.Compress(handle, raw, len(raw), buf, len(buf), byref(count)):
            raise WinError(get_last_error())
        target.write_bytes(len(raw).to_bytes(4, "little") + buf.raw[:count.value])
    finally:
        cab.CloseCompressor(handle)

if __name__ == "__main__":
    legacy = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("dist/back2time.dll")
    pack(Path(sys.argv[1]), Path("build/obj/plugin.lzms"))
    pack(legacy, Path("build/obj/legacy.lzms"))
