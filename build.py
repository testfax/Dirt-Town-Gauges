"""Build or test Dirt Town Gauges from a clean checkout."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent
SRC = ROOT / "src"
OUTPUT = ROOT / "build"
PREFIX = "mods/BucketAngle/"


def run_tests(compiler):
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder) / ("tests.exe" if os.name == "nt" else "tests")
        subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra",
                        str(SRC / "tests.cpp"), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


def build(zig, sdk):
    header = sdk / "modloader.h"
    if not header.is_file():
        raise SystemExit(f"Set --sdk to the folder containing modloader.h. Missing {header}")
    OUTPUT.mkdir(exist_ok=True)
    dll = OUTPUT / "BucketAngle.dll"
    subprocess.run([zig, "cc", "-target", "x86_64-windows-gnu", "-std=c++17",
                    "-Wall", "-Wextra", "-Werror", "-shared", "-O2", "-s",
                    "-fms-extensions", "-fno-rtti", "-I", str(sdk),
                    str(SRC / "BucketAngle.cpp"), "-o", str(dll)], check=True)
    files = {"BucketAngle.dll": dll.read_bytes()}
    for file, target in [("mod.toml", "mod.toml"), ("docs/usage.txt", "README.txt")]:
        files[target] = (ROOT / file).read_text(encoding="utf-8").replace("\n", "\r\n").encode()
    for path in sorted(SRC.iterdir()):
        if path.suffix in {".hpp", ".cpp"}:
            files["docs/source/" + path.name] = path.read_bytes()
    archive = OUTPUT / "BucketAngle.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
        for name, data in sorted(files.items()):
            # Keep rebuilds of this release independent of the local clock.
            info = zipfile.ZipInfo(PREFIX + name, (2026, 12, 13, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            out.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(archive) as check:
        if check.testzip() or any(check.read(PREFIX + key) != val for key, val in files.items()):
            raise SystemExit("Archive verification failed")
    print(archive)
    print("SHA-256", hashlib.sha256(archive.read_bytes()).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test", action="store_true", help="Run standalone tests only")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"), help="Host C++ compiler")
    parser.add_argument("--zig", default="zig", help="Zig executable")
    parser.add_argument("--sdk", type=Path, help="Directory containing modloader.h")
    args = parser.parse_args()
    if args.test:
        run_tests(args.cxx)
    elif args.sdk:
        build(args.zig, args.sdk.resolve())
    else:
        parser.error("Choose --test or specify --sdk")
