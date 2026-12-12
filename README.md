# Sonic the Hedgehog 3 (Mega Drive / Genesis) native port

This repository documents work on a native Windows port of *Sonic the Hedgehog 3*. It contains research notes and measurements only. There is no playable download here.

## Current progress

The Windows build reached Data Select with the European, US and Japanese/Korean retail releases. With a completed save, the European build entered Act 1 of all six main zones. These tests cover stage entry. They do not establish that every act can be completed.

## Game files

The development build requires a matching dump of your own retail cartridge. This repository includes no ROMs, saves, game assets, source code or executables.

## Research notes

- The [regional report](docs/REGIONS_DIFFERENCES.md) compares seven versions across all 21 pairs. The three retail releases differ by one byte, the region letter at `0x1F0`. The report also covers the USA beta, Sega Channel, Sonic Classic Collection and Japan Limited Edition Proto 2.
- [Verification evidence](docs/EVIDENCE.md) explains the boot, save and zone tests, how the comparisons were measured and where the results remain uncertain.
- [CSV and JSON datasets](docs/data/) include [cartridge identities and SHA-256 hashes](docs/data/headers.json), [all 21 pairwise comparisons](docs/data/pairs.csv) and the underlying test results.
