"""Build or test DirtTownGauges from a clean checkout."""
import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent
SRC = ROOT / "src"
OUTPUT = ROOT / "build"
PREFIX = "mods/DirtTownGauges/"


def map_game(path, output):
    """Reconstruct the preferred PE image for the offline C++ checks."""
    raw = path.read_bytes()
    if len(raw) < 64 or raw[:2] != b"MZ":
        raise SystemExit("Expected a Windows executable")
    pe, = struct.unpack_from("<I", raw, 60)
    if pe + 264 > len(raw) or raw[pe:pe + 4] != b"PE\0\0":
        raise SystemExit("Bad PE header")
    count, = struct.unpack_from("<H", raw, pe + 6)
    opt, = struct.unpack_from("<H", raw, pe + 20)
    size, headers = struct.unpack_from("<II", raw, pe + 80)
    start = pe + 24 + opt
    if not (1 <= count <= 96 and start + 40 * count <= headers <= min(size, len(raw))
            and size <= 256 * 1024 * 1024):
        raise SystemExit("Invalid image size or section table")
    mapped = bytearray(size)
    mapped[:headers] = raw[:headers]
    for i in range(count):
        rva, n, source = struct.unpack_from("<III", raw, start + i * 40 + 12)
        if n and (rva < headers or rva + n > size or source + n > len(raw)):
            raise SystemExit("Section outside image")
        mapped[rva:rva+n] = raw[source:source+n]
    output.write_bytes(mapped)


def run_tests(compiler, games, probes, standalone):
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder) / ("tests.exe" if os.name == "nt" else "tests")
        subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra",
                        str(SRC / "tests.cpp"), "-o", str(exe)], check=True)
        failed = False
        for path in probes:
            print("Discovering", path, flush=True)
            mapped = Path(folder) / "probe.bin"
            map_game(path, mapped)
            if subprocess.run([str(exe), "--probe", str(mapped)]).returncode:
                failed = True
        if failed:
            raise SystemExit("One or more game interfaces could not be verified.")
        if probes and not games and not standalone:
            return
        subprocess.run([str(exe)], check=True)
        resolver = exe
        for test in ("hauler", "hauler_clearance", "auto_dump", "excavator_runtime", "seat_memory", "scripted"):
            exe = Path(folder) / (test + (".exe" if os.name == "nt" else ""))
            subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra",
                            "-I", str(SRC), str(ROOT / "tests" / (test + ".cpp")),
                            "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)
        # Only the image resolver accepts game binaries.
        for path in games:
            print("Checking", path, flush=True)
            mapped = Path(folder) / "game.bin"
            map_game(path, mapped)
            subprocess.run([str(resolver), str(mapped)], check=True)


def build(zig, sdk):
    header = sdk / "modloader.h"
    if not header.is_file():
        raise SystemExit(f"Set --sdk to the folder containing modloader.h. Missing {header}")
    OUTPUT.mkdir(exist_ok=True)
    dll = OUTPUT / "DirtTownGauges.dll"
    resource = OUTPUT / "version.res"
    subprocess.run([zig, "rc", "--", str(SRC / "version.rc"), str(resource)], check=True)
    subprocess.run([zig, "cc", "-target", "x86_64-windows-gnu", "-std=c++17",
                    "-Wall", "-Wextra", "-Werror", "-shared", "-O2", "-s",
                    "-fms-extensions", "-fno-rtti", "-I", str(sdk),
                    str(SRC / "DirtTownGauges.cpp"), str(resource), "-o", str(dll)], check=True)
    files = {"DirtTownGauges.dll": dll.read_bytes()}
    for file, target in [("mod.toml", "mod.toml"), ("docs/usage.txt", "README.txt")]:
        files[target] = (ROOT / file).read_text(encoding="utf-8").replace("\n", "\r\n").encode()
    for path in sorted(SRC.iterdir()):
        if path.suffix in {".hpp", ".cpp", ".rc"}:
            files["docs/source/" + path.name] = path.read_bytes()
    for name in ("fixtures.hpp", "relocation.hpp"):
        files["docs/tests/" + name] = (ROOT / "tests" / name).read_bytes()
    archive = OUTPUT / "DirtTownGauges.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
        for name, data in sorted(files.items()):
            # Keep rebuilds of this release independent of the local clock.
            info = zipfile.ZipInfo(PREFIX + name, (2026, 12, 16, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            out.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(archive) as check:
        if check.testzip() or any(check.read(PREFIX + key) != val for key, val in files.items()):
            raise SystemExit("Archive verification failed")
    # Also support updating an extracted folder, which wins over any ZIP.
    version = next(line.split('"')[1] for line in files["mod.toml"].decode().splitlines()
                   if line.startswith("version = "))
    direct = OUTPUT / f"DirtTownGauges_{version}.zip"
    with zipfile.ZipFile(direct, "w") as out:
        for key in ("DirtTownGauges.dll", "mod.toml"):
            info = zipfile.ZipInfo("DirtTownGauges/" + key, (2026, 12, 18, 21, 30, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            out.writestr(info, files[key], compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(direct) as check:
        if check.testzip() or any(check.read("DirtTownGauges/" + key) != files[key]
                                  for key in ("DirtTownGauges.dll", "mod.toml")):
            raise SystemExit("ExtractToMods verification failed")
    # Give the same-version field build a distinct download name. The
    # loader still needs the normal file and folder names inside the ZIP.
    labelled = OUTPUT / f"DirtTownGauges_{version}_R9350-Native.zip"
    labelled.write_bytes(direct.read_bytes())
    print(labelled)
    print(direct)
    print("SHA-256", hashlib.sha256(direct.read_bytes()).hexdigest())
    print(archive)
    print("SHA-256", hashlib.sha256(archive.read_bytes()).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test", action="store_true", help="Run standalone tests only")
    parser.add_argument("--probe", action="append", default=[], type=Path,
                        help="Report discovered features for another game build (repeatable)")
    parser.add_argument("--game", action="append", default=[], type=Path,
                        help="Run offline compatibility tests against dirttown.exe (repeatable)")
    parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"), help="Host C++ compiler")
    parser.add_argument("--zig", default="zig", help="Zig executable")
    parser.add_argument("--sdk", type=Path, help="Directory containing modloader.h")
    args = parser.parse_args()
    if args.test or args.game or args.probe:
        run_tests(args.cxx, args.game, args.probe, args.test)
    elif args.sdk:
        build(args.zig, args.sdk.resolve())
    else:
        parser.error("Choose --test, --probe, --game or --sdk")
