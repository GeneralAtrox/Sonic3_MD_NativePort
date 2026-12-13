"""Build the native dispatcher for a supplied cartridge and recorded PC set."""
from functools import cache
import os
from pathlib import Path
import subprocess
from translate import CartInsn, decode
from gen_nativise import passes


@cache
def audio_objects(directory, optimization="/O2"):
    chips, ym = os.getenv("CHIPS"), os.getenv("YM")
    if not chips and not ym:
        return []
    if not chips or not ym:
        raise ValueError("Set both CHIPS and YM to enable Genesis audio")
    sources = [Path(__file__).resolve().parent / "audio" / "audio.cpp"]
    sources.extend(Path(ym) / ("ymfm_" + name + ".cpp") for name in ("opn", "adpcm", "ssg"))
    subprocess.run(["cl", "/nologo", "/c", optimization, "/MT", "/EHsc", "/std:c++17",
                    "/external:I"+chips, "/external:I"+ym, "/external:W0",
                    "/W4", "/WX", sources[0]], cwd=directory, check=True)
    subprocess.run(["cl", "/nologo", "/c", optimization, "/MT", "/EHsc", "/std:c++17",
                    # Only upstream ymfm uses implicit chip-width narrowing and unused callbacks.
                    "/W4", "/WX", "/wd4100", "/wd4127", "/wd4244", "/wd4389",
                    "/I"+ym, *sources[1:]], cwd=directory, check=True)
    return ["/DGEN_AUDIO", *(src.stem+".obj" for src in sources)]


def compile_shards(flags):
    manifest = Path("gen_sources.txt")
    if not manifest.exists():
        return []
    names = manifest.read_text().splitlines()
    if not names:
        return []
    args = [*flags, "/I"+str(Path(__file__).resolve().parent), "/MP10", "/c", *names]
    Path("gen_compile.rsp").write_text("\n".join(subprocess.list2cmdline([str(a)]) for a in args))
    subprocess.run(["cl", "@gen_compile.rsp"], check=True)
    objects = [str(Path(name).with_suffix(".obj").resolve()) for name in names]
    rsp = Path("gen_objects.rsp").resolve()
    rsp.write_text("\n".join(subprocess.list2cmdline([obj]) for obj in objects))
    return ["@"+str(rsp)]


def generate(cases, data, nativise="off", leaders=()):
    source = Path("generated.inc").resolve()
    digest = 2166136261
    for byte in data:
        digest = ((digest ^ byte) * 16777619) & 0xffffffff
    cases = list(cases)
    passes(nativise)
    if cases:
        from block_emit import generate_blocks
        generate_blocks(cases, nativise, leaders)
        source.write_text("#define GEN_NATIVE 1\nint translated(void);\n")
        return source, digest
    Path("gen_sources.txt").write_text("")
    source.write_text("static int translated(void) { return 0; }\n")
    return source, digest


def lift(data):
    # Sorted instruction addresses only. All opcodes come from the local cartridge.
    index = Path(__file__).with_name("sonic3_offsets.txt")
    for offset in index.read_text(encoding="ascii").splitlines():
        pc = int(offset, 16)
        item, _ = decode(data, pc)
        if not item:
            continue
        try:
            ins = CartInsn(data, pc)
        except (IndexError, ValueError):
            continue
        if not ins.fb and ins.agrees(item[1]):
            yield ins
