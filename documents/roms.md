# The ROMs

It is the console's own program : the menu, two games, the calculator, and what cartridges use. It isn't in the repository, or built in.

## Where they go

**In `/systems/roms/bally-astrocade` on the SD card.** Make the two directories, and put them there, with these names. **The first is needed**, and the others are only other versions of it.

- If the first is missing, or is the wrong size, the display says so. It starts by itself when it is there.
- Or send them from the PC to a board that is running, even one that is waiting : put them in `build/roms/bally-astrocade`, then `python3 source/scripts/control.py roms`.
- **On the PC** the "SD card" is the `-storage` directory, or the one that you are in, so it is `systems/roms/bally-astrocade/` in that. If they aren't there, `roms/bally-astrocade/` beside the program is looked in.

## What is needed

| File | Bytes | | SHA-256 |
| --- | --- | --- | --- |
| `astro.bin` | 8192 | The one that nearly all of them had, of 1978 | `f01220d94b82145a6d18f114ff59be9c178f69de24f8ad0f4d19eee8b86b17c7` |
| `bioswhit.bin` | 8192 | The first, of 1977 | `d3b8629d8585ef4c97f6669c4f2df8c3858f36dcbe49621404d81379b8aa2d82` |
| `ballyhlc.bin` | 8192 | The Bally Home Library Computer's | It wasn't here to look at. Its CRC is `d7c517ba` |

They have the same names in MAME, where they are in `astrocde.zip`. In the TOSEC collection the first is `Bally Professional Arcade BIOS (1978)(Bally).bin`, and the second `Astrocade BIOS (1977)(Bally).bin`.

## May they be published ?

Nothing was found that says so. They are Bally's, so they aren't here.
