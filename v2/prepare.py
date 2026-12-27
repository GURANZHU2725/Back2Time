"""Prepare a private MSVC, Windows SDK and Qt tree for the v2 developer build."""
from pathlib import Path
import hashlib
import json
import subprocess
import urllib.parse
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent / "build" / "sdk"


def archive(pkg):
    dest = ROOT / (pkg["name"] + ".zip")
    candidate = dest
    if not dest.exists():
        candidate = dest.with_suffix(".part")
        subprocess.run(["curl.exe", "--proto", "=https", "--proto-redir", "=https",
                        "-fL", "--retry", "3", "-o", str(candidate), pkg["url"]], check=True)
    with candidate.open("rb") as src:
        if hashlib.file_digest(src, "sha256").hexdigest() != pkg["hash"]:
            raise ValueError(f"SHA-256 mismatch for {candidate}")
    if candidate != dest:
        candidate.replace(dest)
    return dest


def output_name(package, name):
    name = urllib.parse.unquote(name).replace("\\", "/")
    if name.endswith("/") or ".." in name or ":" in name:
        return None
    if package == "qt":
        if "/private/" in name:
            return None
        if name.startswith(("include/QtCore/", "include/QtGui/", "include/QtWidgets/",
                            "include/QtNetwork/", "include/QtSvg/", "lib/Qt6Core.lib",
                            "lib/Qt6Widgets.lib", "lib/Qt6Gui.lib", "lib/Qt6Network.lib",
                            "lib/Qt6Svg.lib", "mkspecs/win32-msvc/")):
            return "qt/" + name
    elif package.startswith("microsoft.windows"):
        if name.startswith(("c/Include/10.0.26100.0/um/", "c/Include/10.0.26100.0/shared/",
                            "c/Include/10.0.26100.0/ucrt/", "c/Include/10.0.26100.0/winrt/",
                            "c/um/x64/", "c/ucrt/x64/", "c/bin/10.0.26100.0/x64/")):
            return name
    elif name.startswith("Contents/VC/Tools/MSVC/") and not name.endswith(".pdb"):
        return "vc/" + name.split("/", 5)[-1]
    return None


def main():
    ROOT.mkdir(parents=True, exist_ok=True)
    for pkg in json.loads((HERE / "toolchain.json").read_text(encoding="utf-8")):
        print("Checking", pkg["name"], flush=True)
        with zipfile.ZipFile(archive(pkg)) as z:
            for member in z.infolist():
                rel = output_name(pkg["name"], member.filename)
                if not rel:
                    continue
                target = ROOT / rel
                if not target.resolve().is_relative_to(ROOT.resolve()):
                    raise ValueError(f"Invalid output location {target}")
                target.parent.mkdir(parents=True, exist_ok=True)
                data = z.read(member)
                if target.is_file() and target.read_bytes() == data:
                    continue
                target.write_bytes(data)
    print("SDK ready in", ROOT)


if __name__ == "__main__":
    main()
