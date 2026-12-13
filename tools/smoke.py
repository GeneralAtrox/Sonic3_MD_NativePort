"""Exercise the native runtime with temporary data, without a private recording."""
import argparse
import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def require(value, detail):
    if not value:
        raise RuntimeError(detail)


def check(runtime, roms, region, root):
    exe = runtime / (region + "play.exe")
    rom = roms / (region + ".md")
    hz = 50 if region == "Europe" else 60
    start = 61 * hz
    stop = start + 10
    buttons = "START@180+5,START@350+5,START@530+5,START@700+5,RIGHT@850+800,A@1340+8"

    def run(label, *args):
        out = root / region / label
        out.mkdir(parents=True)
        cmd = [exe, "--rom", rom, "--headless", "--no-dialog", "--present", "tick",
               "--temporary-save", "1", "--data-directory", out, "--save-dir", out,
               "--scene-dir", out, "--scene-state", "off", "--log", out/"port.log",
               "--seconds", "300", "--size", "960x540", *args]
        env = os.environ.copy()
        env.pop("GENESIS_SAVE_DIR", None)
        result = subprocess.run(cmd, cwd=out, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, timeout=300)
        log = (out/"port.log").read_text(encoding="utf-8", errors="replace")
        require(result.returncode == 0 and "out of step" not in log, (label, log[-1600:]))
        return out, log

    fixed = ["--fixed-clock", "1", "--check-fields", "120,1000,1800", "--frames", "1801"]
    ref, _ = run("reference", *fixed, "--input", buttons, "--scene-dump-at", "1800")
    tape, = ref.glob("*.ptrec")
    replay, log = run("replay", *fixed, "--replay", tape, "--addons", "off")
    require("session: the recording ends at pad read 1800" in log, log[-1000:])
    off, _ = run("stock", *fixed, "--input", buttons, "--addons", "off")
    for tick in (120, 1000, 1800):
        for ext in ("bin", "bmp"):
            name = f"{tick}.{ext}"
            data = (ref/name).read_bytes()
            require(data == (off/name).read_bytes() == (replay/name).read_bytes(), (region, name))
    require((ref/"120.bmp").read_bytes() != (ref/"1800.bmp").read_bytes(), "static output")
    print(region, "PASS boot, recording, replay and stock RAM/VRAM/pixels", flush=True)

    shot = root / region / "scrub.bmp"
    out, log = run("rewind", "--warp", "--input", buttons, "--addons", "off",
                   "--scrub-at", str(start), "--scrub-shot", shot, "--frames", str(stop),
                   "--rewind-test", f"{start}->{hz}")
    require(f"rewind: restored {start} -> {hz}," in log, log[-1800:])
    require("scrub: 601 frames, Scene saved" in log and shot.stat().st_size > 10000, log[-1800:])
    oldest, = out.glob("*.json")
    doc = json.loads(oldest.read_text(encoding="utf-8"))
    require(doc["schema_rev"] == 2 and doc["scene"]["vblank"] == hz, doc["scene"])
    require(oldest.with_suffix(".ptrec").is_file(), "missing historical recording")
    print(region, "PASS 60 s restore, 601 scrub samples, oldest scene and recording", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("roms", type=Path)
    args = parser.parse_args()
    runtime = args.runtime.resolve()
    regions = json.loads((runtime/"manifest.json").read_text(encoding="utf-8"))["regions"]
    with TemporaryDirectory() as folder:
        for region in regions:
            check(runtime, args.roms.resolve(), region, Path(folder))


if __name__ == "__main__":
    main()
