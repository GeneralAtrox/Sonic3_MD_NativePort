# Sonic the Hedgehog 3 · Mega Drive / Genesis native port

Build a Windows x64 player from source and your own legally obtained retail Sonic 3 cartridge dump. Europe, USA and Japan/Korea are supported. The source includes the 68000 translator, runtime, sound board, Windows host, widescreen add-on and verification tools. There is no playable download. You supply the ROM for both compilation and play.

## Playing

**Game → Customise** opens the in-game settings. **Author's Selection** starts enabled for a fresh interactive game and enables all curated native improvements. One click turns it off and selects Original. Click **Done** to save. Use `--addons off` for the stock rendering path from the command line. The customiser also supports named presets and audio stem levels. Restart to apply mix changes.

- **100% pure-observer widescreen** extends the view up to 21:9. The renderer observes the original game state without changing the simulation, camera limits or collision rules. Blue Spheres recovers exact integer depth from the ROM projection for culled orbs. A smooth pillarbox wipe closes around locked boss arenas. Rescued Flickies continue across the margins entirely in the renderer. Hydrocity includes water-wall and title-card fixes. Some screens retain the original framing.
- **Gameplay rewind** keeps up to 60 seconds of history. Press **Backspace** to go back five seconds at a time. Open **Game → Scrub last 60 seconds** with **F6** for the visual timeline. Step through previews with Left and Right, dump the selected frame or resume at its checkpoint. History is unavailable during replay, fixed-clock checks and online sessions.
- **Input → Controls** has three tabs — **Game Controls**, **Keyboard** and **Mouse**. Rebind shortcuts here. The default directional keys are the arrows. Z, X and C press A, B and C. Enter presses Start.
- **F5** quick saves, **F8** quick loads and **Tab** fast-forwards while held. Save states are separate from cartridge progress. Use **File → Restart without saving** for a temporary fresh game.
- **Audio stems** let you adjust individual sound sources. Opening menus or pausing ramps audio down and back up. The title bar keeps the controls under Input.
- **Help → Copy agent prompt** (**F9**) writes a v2 scene report, screenshot and input recording for reproducing a problem. The report can contain local paths and command-line arguments. Review it before sharing. Headless runs leave the clipboard alone.

## Build on Windows

Use Git, Visual Studio 2022 with Desktop development with C++ and a Windows SDK, Python 3.12, CMake 3.24 or newer, Ninja and an x64 SDL3 development installation. Tested with MSVC 14.44 and SDL 3.4.14. Use a Git checkout so the build can record its source revision.

Run the following in an **x64 Native Tools Command Prompt** with Python, CMake, Ninja and vcpkg on PATH. Start in a writable parent directory. The example keeps all dependencies, builds, ROMs and user data outside the source checkout.

```bat
git clone https://github.com/GeneralAtrox/Sonic3_MD_NativePort.git
git clone https://github.com/floooh/chips.git
git -C chips checkout --detach 7ef8776f637a6424ac615da64de6b968b06de791
git clone https://github.com/aaronsgiles/ymfm.git
git -C ymfm checkout --detach 7c14828549bcfc0fde5347aa32518eb25386d68b
vcpkg install sdl3:x64-windows --x-install-root="%CD%\deps"
py -3.12 -m venv .venv
call .venv\Scripts\activate.bat
python -m pip install -r Sonic3_MD_NativePort\requirements.txt
mkdir roms
```

Place the raw, headerless 2 MiB dump in `roms` with the corresponding name. Only the region you build is required. The build verifies the full SHA-256 before generating code. See the [cartridge identities](docs/data/headers.json) for the other releases studied.

| Cartridge | Filename | REGIONS | Player |
| --- | --- | --- | --- |
| Europe (PAL) | `Europe.md` | `Europe` | `Europeplay.exe` |
| USA (NTSC) | `USA.md` | `USA` | `USAplay.exe` |
| Japan/Korea (NTSC) | `Japan.md` | `Japan` | `Japanplay.exe` |

Build and test the USA version, then run it from the same prompt.

```bat
cmake -S Sonic3_MD_NativePort -B build -G Ninja -DREGIONS=USA ^
  -DROMS="%CD%\roms" -DSDL3_ROOT="%CD%\deps\x64-windows" ^
  -DCHIPS="%CD%\chips\chips" -DYM="%CD%\ymfm\src"
cmake --build build
ctest --test-dir build --output-on-failure
mkdir saves\USA
build\runtime\USAplay.exe --rom "%CD%\roms\USA.md" --data-directory "%CD%\saves\USA"
```

Use a fresh build directory when changing regions. Use `"-DREGIONS=Europe;USA;Japan"` for all three. For another region change the executable, ROM and save directory together. If SDL3 is already installed, set `SDL3_ROOT` to the directory containing `include\SDL3`, `lib\SDL3.lib` and `bin\SDL3.dll`.

The builder reads the [instruction address index](targets/genesis_m68k/sonic3_offsets.txt) and translates instructions from your ROM into C blocks. An interpreter handles uncovered instructions. Keep the generated sources, binaries, captures, saves and recordings private. MSVC builds with `/W4 /WX`. External chip headers, upstream ymfm and vendored Dear ImGui have scoped warning exceptions. See [audio dependencies and licenses](targets/genesis_m68k/audio/README.md) and the [Dear ImGui license](port/base/third_party/imgui/LICENSE.txt).

## Verification

CTest validates the source stamp, regional executable and cartridge hashes and SDL3. [The smoke test](tools/smoke.py) generates its own temporary recording, checks headless replay and `--addons off` against scripted reference pixels, RAM and VRAM, and exercises a full 60-second restore and the scrub timeline. It uses the Direct3D 11 software renderer for the timeline.

[verify_sonic3_live.py](targets/genesis_m68k/verify_sonic3_live.py) is an additional PAL regression suite. It requires nine specific original recordings and their matching JSON and BMP files. These private inputs are excluded. With that archive, pass the installed game directory (containing `runtime` and `roms`), archive directory and a new output directory. It compares retail with three wider views across 44 replays, including the boss wipe, Flicky, Blue Spheres and Hydrocity. These route checks do not establish that every act can be completed.

## Research notes

- The [regional report](docs/REGIONS_DIFFERENCES.md) compares seven versions across all 21 pairs. The three retail releases differ by one byte, the region letter at `0x1F0`. The report also covers the USA beta, Sega Channel, Sonic Classic Collection and Japan Limited Edition Proto 2.
- [Verification evidence](docs/EVIDENCE.md) explains the boot, save and zone tests, how the comparisons were measured and where the results remain uncertain. The Windows build reached Data Select in all three regions. With a completed save, the European build entered Act 1 of all six main zones.
- [CSV and JSON datasets](docs/data/) include [cartridge identities and SHA-256 hashes](docs/data/headers.json), [all 21 pairwise comparisons](docs/data/pairs.csv) and the underlying test results.
