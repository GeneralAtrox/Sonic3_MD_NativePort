# Sonic 3 verification evidence

[Regional report](REGIONS_DIFFERENCES.md) · [Datasets](data/) · [Project home](../README.md)

## Dataset index

The comparison uses `EU` (Europe), `US` (USA), `JP` (Japan/Korea), `Beta` (USA beta), `Channel` (USA Sega Channel), `Collection` (USA Sonic Classic Collection) and `Proto2` (Japan Limited Edition Proto 2). Offsets start at zero. CSV files have a header row. Counts are decimal and offsets prefixed with `0x` are hexadecimal.

| Dataset | Coverage | What it records |
| --- | ---: | --- |
| [headers.json](data/headers.json) | 7 images | Header fields, checksums and SHA-256 hashes of each image and its body |
| [pairs.csv](data/pairs.csv) | 21 pairs | Changed bytes by section, runs of differences and unmatched length |
| [sparse.csv](data/sparse.csv) | 459 offsets | Every changed position for the 10 pairs with fewer than 1,024 differences |
| [pages.csv](data/pages.csv) | 3,584 pages | SHA-256 and changed byte counts against Europe for each 4 KiB page |
| [instructions.csv](data/instructions.csv) | 77 sites | Changes to traced 68000 instructions in Classic Collection |
| [access.csv](data/access.csv) | 4,858 ranges | Cartridge reads by zone and source |
| [areas.csv](data/areas.csv) | 102 rows | Changed bytes by access type and zone relative to Europe |
| [anchors.csv](data/anchors.csv) | 3,148 comparisons | Exact 256-byte block matches in the two prototypes |
| [verification.json](data/verification.json) | 9 runs | Boot and Data Select results across three retail releases |
| [zones.json](data/zones.json) | 6 runs | European Act 1 entry checks and final frame hashes |
| [workloads.csv](data/workloads.csv) | 89 runs | Native execution counts and audio measurements |
| [checkpoints.csv](data/checkpoints.csv) | 252 samples | State and pixel comparisons with Genesis Plus GX |
| [corpus.csv](data/corpus.csv) | 552 images | Broader Mega Drive compatibility checks across three engines |

## Windows x64 tests · 12 December 2026

The three retail releases passed the build's SHA-256 check. The four alternative editions failed it as expected. The test builds used Python 3.12.10, Capstone 5.0.7, MSVC 14.44, Windows SDK 10.0.28000.0 and SDL 3.4.14.

| Standalone checks | Runs | Frames per run | Native 68000 instructions | Fallbacks |
| --- | ---: | ---: | ---: | ---: |
| [Idle boot and two Data Select profiles per region](data/verification.json) | 9 | 600 or 976 | 100,926,883 | 0 |
| [European zone entries with a completed save](data/zones.json) | 6 | 1,950 | 175,053,664 | 0 |

The tests ran headless with a fixed clock. Each run logged **zero stereo pairs submitted and zero device energy**. The sound board still runs. These tests do not assess audible output, display latency or interactive controller response.

The donor is a completed save used for stage selection. The two menu checks press Start at ticks 683 and 698. They require Data Select (mode `4C`), different final frames for empty and cleared profiles, and a byte-identical donor after exit. The zone check cycles the first slot with one to six Up presses, starts the selected stage and checks gameplay mode `0C`, zone ID and Act 1. Each run has a new temporary profile. The frame hash starts at 2166136261 and XORs each 32-bit pixel before multiplying by 16777619 modulo 2³². Use these as regression checks. The routes do not play through entire acts.

## Earlier development tests

These earlier measurements cover a larger test set. The 552-image compatibility survey includes games beyond Sonic 3.

* [89 workloads](data/workloads.csv) recorded 55,545 frames and **906,931,001 native 68000 instructions**, including 13,504 jumps in writable RAM. No interpreter fallbacks occurred. The `ram` column counts native jumps. The cases include 36 seeded campaign points with movement and 36 controls, eight special stages, one bonus case, five races, competition, main play and UI. The parity check compared state fields, sampled video, PCM, address traces and final saves with the earlier interpreter control. These counts say nothing about native Z80 execution.
* [Checkpoint measurements](data/checkpoints.csv) compare the European campaign to Genesis Plus GX. All 36 starts matched 13 state fields at frame 240 after aligning the gameplay timer. Across 252 samples, 16 frames matched pixels at the same anchor and 238 matched at the fixed one-frame-earlier GX phase. These are separate comparisons. Gameplay timing remains approximate. USA main entered gameplay at tick 1,029 versus 1,037 on both references.
* [Corpus results](data/corpus.csv) cover 552 unique hashes from the European collection. It includes regional and alternate releases. Idle and scripted input ran for 600 ticks on each of three engines, giving 3,312 attempts. Both routes completed for 541 port images, 551 GX images and 547 BlastEm images. All three completed both routes for 539 images. The port's 11 exclusions were five invalid PCs, five unsupported save declarations and one oversized image.
* The final sweep reran 1,082 previously completing port routes. Blank final counts mark exclusions. Static output required at most three distinct frame hashes **and** solid port frames on at least three samples where the two references agreed on a nonflat frame. The count fell from seven flagged images to zero. Three routes retained only one hash outside that criterion. Completion and the static screen test alone do not establish playability.

At the original 60-tick sampling interval, normalized video matched Genesis Plus GX on 5,973 of 10,775 comparable samples and BlastEm on 6,010 of 10,719. Where both references agreed on a nonflat image, the port matched 4,658 of 7,396. The comparison used common geometry, cropped 240-line output to 224 rows and normalized channel levels. It did not search neighboring ticks. No original-hardware comparison was made.

| Reference core | Tested DLL SHA-256 |
| --- | --- |
| Genesis Plus GX | `ab7a9a6d6a38c19e2b642decd3c2b6440dc9978c324c00845bae015845cc33c4` |
| BlastEm | `c08ff0c592c9ee7688c8e4ec94a63933c39977af72e537b41f67073d17711dc9` |

## Address coverage

The development tests recorded 26,436 distinct 68000 instruction addresses. The union of European and US development sites contained 25,530 addresses. The six donor routes added 906. All retail images have the same body. The build decodes each site from the supplied cartridge, checks the instruction length and emits a C switch locally. Unobserved instructions use the shared interpreter. Absolute long jumps in RAM fetch the current destination each time.

[Access ranges](data/access.csv) came from instrumented interpreter runs of the six European donor routes. Ranges are half-open. Bit 0 marks cartridge reads by the 68000 bus during ticks 1,150–1,949, bit 1 marks ROM-sourced VDP DMA in that interval and bit 2 marks sound-board Z80 bank reads throughout the 1,950 ticks. The CPU bus includes instruction fetches. The comparison removes traced instructions and separates DMA and sound reads from other data. The `*_data` rows include DMA and exclude traced instructions. Per-zone sets can overlap. The [regional comparison](REGIONS_DIFFERENCES.md) uses those recorded masks. No symbols were available for the prototypes. An unclassified address may contain either code or data.

## Timing

Normal play uses 3,420 master clocks per line, 313 lines at 53,203,424 Hz for PAL and 262 at 53,693,175 Hz for NTSC. Fixed-clock tests follow the host's integral tick schedule.
