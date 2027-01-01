# The tests

`python3 source/tests/astrocade/run.py` needs `build/astrocade`, and nothing else. It takes about 2 seconds, and GitHub runs it too.

**It makes ROMs and cartridges of its own**, which are small Z80 programs, and has nothing of Bally's. With them :

- Ordinary and fine pixels at each side, in all eight colours, the border, and where it all ends.
- The magic : each shift, turned over, on its side, expanded, and OR and XOR with the intercept.
- Every switch and key, and the knobs.
- What memory can be read and written, for each ROM, with and without the 44K, and with each size of cartridge.
- Interrupts : how many, and on which line, of both kinds.
- The tones' pitch and how loud they are, the noise and the vibrato.
- How much a Z80 does in 100 frames.
- Files that aren't cartridges.

`python3 source/tests/mame/compare.py <cartridge, directory or none>` compares the memory of the picture with MAME's. It needs MAME, and the real ROM.
