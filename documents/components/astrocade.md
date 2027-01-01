# components/astrocade : the console

`ast_machine.c` has the memory, the picture chip, the ports and the frame. The Z80 is built in it.

**Memory** is 16 pages of 4K, each of which has where it is read and where it is written. `_MakeMap()` sets them, for the ROM, the cartridge and the memory. One that can't be written goes to a spare page. A write to the first is the magic : `_Magic()`.

**A frame** is 262 lines, each 455 fine pixels, which is 113.75 of the Z80's clocks. So time is kept in fine pixels. At the start of each line its interrupt may be asked for. At the end of it, the line is sent to be drawn as it is then.

`ast_run.c` keeps it in time : a frame at a time, by the clock, at the speed that was chosen.

## The picture : `ast_video.c`

Each line goes in a queue to core 1 : its bytes, the eight colours, and where the left's end. That makes it 3 lines of the display, with pixels 5 wide, or 2 and 3 for the fine ones. A line that hasn't changed isn't drawn.

## The sound : `ast_sound.c`

Each write to one of its registers goes in a queue to core 1, with its time in clocks. There all the counters are run, from one change to the next.

## The controllers and keypad : `ast_controls.c`

Keys go by where they are on the keyboard. Gamepads, `control.py` and `-hold` press the same switches. For BASIC, what is typed goes in a queue. Each is a shift and a key of the keypad, held for 4 frames each with 4 between them.

## Cartridges : `ast_cartridge.c`

The file is checked before the old one is taken out. `../cartridges.md` has what can be in one.
