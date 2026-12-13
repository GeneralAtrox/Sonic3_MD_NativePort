"""Verify every regional executable, ROM and SDL DLL in a Genesis runtime.

Nearest existing: build_host.py builds regional executables without checking deployed files.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
INPUTS = ["port/base", "targets/genesis_m68k", "port/saturn/sat_m68k*",
          "port/tools/nativiser_timing.py", "tools/m68k_translate.py", "CMakeLists.txt", "requirements.txt"]


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def source_hash():
    # Use the same input list for Git checkouts and downloaded source ZIPs.
    paths = []
    for pattern in INPUTS:
        for path in ROOT.glob(pattern):
            if path.is_dir():
                paths.extend(p for p in path.rglob("*") if p.suffix in
                             {".py", ".c", ".cpp", ".h", ".hpp", ".txt", ".md"} and p.is_file())
            else:
                paths.append(path)
    tree = hashlib.sha256()
    for path in sorted(paths):
        tree.update(path.relative_to(ROOT).as_posix().encode() + b"\0")
        tree.update(bytes.fromhex(sha(path)))
    return tree.hexdigest()


def stamp():
    checkout = (ROOT / ".git").exists() and shutil.which("git")
    return {"git_commit": git("rev-parse", "HEAD").decode().strip() if checkout else "archive",
            "dirty": bool(checkout and git("status", "--porcelain", "--", *INPUTS)),
            "source_hash": source_hash()}


def current_player(runtime, region):
    """Fast launcher check independent of Git and build tool discovery."""
    try:
        manifest = json.loads((runtime / "manifest.json").read_text(encoding="utf-8"))
        return (manifest["regions"][region]["exe_sha256"] == sha(runtime / (region + "play.exe"))
                and manifest["sdl_sha256"] == sha(runtime / "SDL3.dll")
                and manifest["build"]["source_hash"] == source_hash())
    except (OSError, ValueError, KeyError, TypeError):
        return False


def verify(runtime, roms):
    current = stamp()
    if current["dirty"]:
        raise ValueError("uncommitted build inputs")
    manifest = json.loads((runtime / "manifest.json").read_text(encoding="utf-8"))
    if manifest["build"] != current or manifest["sdl_sha256"] != sha(runtime / "SDL3.dll"):
        raise ValueError("stale source, commit or SDL3.dll")
    regions = manifest["regions"]
    actual = {p.name for p in runtime.glob("*.exe")}
    if not regions or actual != {r + "play.exe" for r in regions}:
        raise ValueError("missing or unverified executable")
    for region, entry in regions.items():
        if region not in ("USA", "Europe", "Japan"):
            raise ValueError("unexpected region")
        exe = runtime / (region + "play.exe")
        if sha(exe) != entry["exe_sha256"] or sha(roms / (region + ".md")) != entry["rom_sha256"]:
            raise ValueError(f"{region} executable or ROM mismatch")
        version = subprocess.check_output([exe, "--headless", "--no-dialog", "--version-json"],
                                          timeout=5, cwd=runtime)
        if json.loads(version) != current:
            raise ValueError(f"{region} executable stamp mismatch")
    return current


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--roms", type=Path)
    parser.add_argument("--current", choices=("USA", "Europe", "Japan"))
    parser.add_argument("--live-dumps", type=Path, help="Sonic 3 PAL scene dump archive")
    parser.add_argument("--live-out", type=Path, help="new directory for Sonic 3 live checks")
    args = parser.parse_args()
    if args.current:
        raise SystemExit(0 if current_player(args.runtime, args.current) else 1)
    if bool(args.live_dumps) != bool(args.live_out):
        parser.error("specify --live-dumps and --live-out together")
    path = args.runtime.resolve()
    roms = (args.roms or path.parent / "roms").resolve()
    print("PASS", path, verify(path, roms))
    if args.live_dumps:
        from verify_sonic3_live import capture, check
        out = args.live_out.resolve()
        capture(path/"Europeplay.exe", roms/"Europe.md", args.live_dumps.resolve(), out)
        check(out)
