# Sonic 3 regional and version differences

[Verification evidence](EVIDENCE.md) · [Datasets](data/) · [Project home](../README.md)

**Europe, USA and Japan/Korea are identical except for the region letter at `0x1F0`.** Their reset vectors, 68000 code, music, graphics and level data match byte for byte. The development build uses the retail release to select timing and the save filename. The other four images are comparison inputs only.

## Header and identity

All seven report `SEGA GENESIS`, domestic and export title `SONIC THE HEDGEHOG 3` (spaces collapsed), reset PC `0x206` and work RAM `0xFF0000–0xFFFFFF`. The beta carries October 1993 in the header. The rest say November 1993. The stated ROM ends are inclusive. The calculated checksum sums big-endian 16-bit words from `0x200` to EOF modulo 65,536.

| Image | Flags | Product | MiB | Stored / calculated | Save | Different bytes vs EU |
| --- | --- | --- | ---: | --- | --- | ---: |
| Europe | E | GM MK-1079 -00 | 2 | A8F2 / A8F2 | RA F820 | 0 |
| USA | U | GM MK-1079 -00 | 2 | A8F2 / A8F2 | RA F820 | 1 |
| Japan/Korea | J | GM MK-1079 -00 | 2 | A8F2 / A8F2 | RA F820 | 1 |
| USA Beta | JUE | GM 00001079-00 | 2 | 1019 / 1903 | blank | 2,001,843 |
| USA Sega Channel | U | GM MK-1079 -00 | 2 | A8F2 / A8F2 | RA F820 | 16 |
| USA Sonic Classic Collection | U | GM MK-1079 -00 | 2 | 93A5 / D3A5 | RA F820 | 99 |
| Japan Limited Edition Proto 2 | JUE | GM MK-1079 -00 | 4 | BFE3 / 63F6 | RA F820 | 1,767,470 + 2 MiB extra |

[Headers and full SHA-256 values](data/headers.json) include both the whole image and the body after the first 512 bytes. A checksum discrepancy describes the supplied dump. Its cause is unknown. [All 21 pairs](data/pairs.csv) separate vectors, cartridge header, common body and extra length. Counts compare identical offsets, including the shared first 2 MiB of Proto 2.

## What changed

* **Sega Channel** differs from USA at just 15 positions in `0x1C8–0x1DF`, where header metadata is blanked. Its body hash matches all three retail images. The build checks the entire file and rejects this edition.
* **Classic Collection** changes two checksum bytes and 96 body bytes relative to USA. The changes extend from `0x81A` through `0x5542C`. Of 77 affected traced instructions, 68 short conditional branches become line-A or line-F encodings, two byte arithmetic instructions become NOPs and seven moves change operands. [Instruction sites](data/instructions.csv) use `invalid` for encodings rejected by the 68000 decoder. No assumptions about the collection's host software are needed.
* **Beta** changes 42 vector bytes, 54 header bytes and 2,001,747 body bytes relative to EU. Its blank save declaration and extensive changes rule out treating this as a region switch.
* **Proto 2** has initial SP `0x01000000` and a 4 MiB address range. The RA window now overlaps the image. A linear 2 MiB retail save mapping would be inappropriate. Much of its sampled level data survives at different offsets.

## Code, music and level data

These are changed bytes at European retail addresses. Each column covers a measured subset. Large shifts can make identical content compare unequal.

| Compared with EU | Traced 68000 | Z80 audio reads | VDP DMA | Other zone reads | Remaining body |
| --- | ---: | ---: | ---: | ---: | ---: |
| Bytes sampled | 96,754 | 53,104 | 151,792 | 258,538 | 1,536,452 |
| USA, Japan/Korea or Sega Channel | 0 | 0 | 0 | 0 | 0 |
| Beta | 90,321 | 52,436 | 146,738 | 252,332 | 1,459,920 |
| Classic Collection | 79 | 0 | 0 | 3 | 14 |
| Proto 2 | 89,765 | 501 | 138,589 | 253,854 | 1,284,750 |

A second pass searched each entire prototype at any byte alignment for exact 256-byte retail blocks. Only aligned blocks wholly within one sampled class and containing at least eight distinct byte values qualified. In Proto 2, **500 of 512 graphics DMA blocks** have a unique match elsewhere and the other 12 have multiple matches. All 169 audio blocks match at their original offsets. In the beta, 203 graphics blocks and 17 audio blocks have a unique match elsewhere. Smaller changes can fall outside these blocks. [Block matches](data/anchors.csv) record the offsets.

[Per-zone counts](data/areas.csv) cover Angel Island, Hydrocity, Marble Garden, Carnival Night, IceCap and Launch Base. The audio sample includes music, effects and shared sound data. Data read during a level can also include common routines, tables and sprites. These measurements cannot identify individual songs or prove that a stage plays identically.

## Builds and saves

| Input | Windows x64 build | 600-frame boot | Completed save at frame 976 |
| --- | --- | --- | --- |
| Europe | Passed, PAL | 8,860,078 native | Data Select, unchanged |
| USA | Passed, NTSC | 7,407,638 native | Data Select, unchanged |
| Japan/Korea | Passed, NTSC | 7,407,638 native | Data Select, unchanged |
| Beta, Channel, Collection, Proto 2 | SHA-256 rejected | Untested | Untested |

The retail header declares odd-byte nonvolatile RAM at `0x200001–0x2003FF`, 512 bytes in total. The runtime stores the cartridge bytes without an emulator wrapper. The header alone does not distinguish physical SRAM from FRAM. The [save checks](data/verification.json) used the same completed save across the three verified builds under different filenames. The `Japan` records refer to Japan/Korea. All three produced different final frames with and without the completed save. A matching save header on another edition is insufficient evidence of compatibility.

## How to check the comparison

Match each image to the whole-file SHA-256 in [headers.json](data/headers.json). For each row in [pairs.csv](data/pairs.csv), compare the first `overlap` bytes at equal offsets. Count changes in the vectors (`0x000–0x0FF`), header (`0x100–0x1FF`) and body (from `0x200`). Their sum is `different`. The `extra` column counts bytes beyond the shorter image separately.

For example, USA and Classic Collection differ at 98 positions. Two are in the header and 96 in the body. The comparison with Europe adds the region letter, giving 99 differences.

[Page hashes](data/pages.csv) cover 4 KiB pages of each alternate image. A blank delta denotes the Proto 2 extension. [Sparse offsets](data/sparse.csv) enumerate every changed position for pairs with fewer than 1,024 differences. [Evidence and measurement method](EVIDENCE.md) describe how the retail masks were collected.
