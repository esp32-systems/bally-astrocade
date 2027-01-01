# Cartridges

A file is a copy of the cartridge's ROM, with nothing added. The console has it at $2000. It is 2K, 4K or 8K, and there is nothing after a shorter one.

| The first byte | |
| --- | --- |
| $55 | It adds its games to the menu. The next two are the address of the first, and the ROM does the rest |
| $C3 | A jump. It is run as soon as the console starts, as BASIC is |

A file that starts with anything else is refused.

## Multi-cartridges

One of 256K or 512K has 64 or 128 banks of 4K. The last is always at $2000. The one at $3000 is chosen by reading from the last 64, or 128, addresses before $4000.

They were tried only with files made for the tests, as none was at hand.

## Writing one

`development/hardware.md` has the memory and the ports. The ROM has routines to draw, print, play music and read the controllers, which most cartridges use.
