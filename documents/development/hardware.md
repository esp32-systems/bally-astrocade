# The hardware

## The parts

A Z80, and three chips of Bally's that its arcade machines have too : one for the addresses, one for the picture's data, and one for the keypad, the controllers and the sound. Then 8K of ROM and 4K of memory.

| | |
| --- | --- |
| The Z80's clock | 1.7898MHz, a quarter of the fine pixels' |
| A line | 455 fine pixels, 113.75 clocks |
| A field | 262 lines, 60.05 a second |

## Memory

| | |
| --- | --- |
| $0000-$1FFF | The ROM. **A write to $0000-$0FFF is magic** |
| $2000-$3FFF | The cartridge |
| $4000-$4FFF | The 4K. The picture is the first 3840 bytes, in most programs |
| $5000-$FFFF | What is in a box on the back |

## The picture

160 pixels, 40 bytes, and two lines for each row. Bit 0 of port 8 makes it 320, 80 bytes, and a line for each : the arcade machines have the memory for that, and this has enough for only 51 lines. Two bits choose the colour.

It starts on the television's 23rd line, 16 fine pixels in. Port $A has the line where it ends. Round it is the border, which is one of the four colours.

**The four colours are ports 0-3 on the right and 4-7 on the left.** Port 9 has where they meet, in bytes (bits 0-5), and the border's colour (6-7). A colour's bits 0-2 are how bright it is. The others are which of 31 colours round a circle, and 0 is grey.

## The magic

What is written to $0000-$0FFF goes to $4000 up, changed as port $C says. In this order :

| Bit | |
| --- | --- |
| 3 | Expand : 4 bits, the top ones and then the bottom by turns, each become one of the two colours in port $19 (bits 0-1 for a 0, and 2-3 for a 1) |
| 2 | Rotate : four writes are kept, and the next four write them on their side |
| 0-1 | If not, shift right by so many pixels, with the end of the last byte coming in |
| 6 | Turn it over |
| 4, 5 | OR, or XOR, it with what is there |

Writing port $C starts all of it again. Reading port 8 says if an OR or XOR put a pixel on one that wasn't 0 : bits 0-3 for each pixel of a byte since it was last read, and 4-7 for the last write.

## Interrupts

Port $F has the line, counted from the picture's first, port $D the vector, and bit 3 of port $E turns it on. If bit 2 is on it is only there for one instruction. If not it stays until it is taken.

## The chip of the sound

| Port, out | |
| --- | --- |
| $10 | The master counter |
| $11, $12, $13 | Tones A, B and C. Each is clock / (2 * (master + 1) * (n + 1)) |
| $14 | Vibrato : how far (bits 0-5), and how fast (6-7) |
| $15 | C's volume (0-3), noise and not vibrato changes the master counter (4), and noise is heard (5) |
| $16 | A's volume (0-3), and B's (4-7) |
| $17 | The noise's volume (4-7), and how much it changes the master counter (all of it) |
| $18 | The one that the Z80's B says, for OTIR. Port $B does the same for the colours |

| Port, in | |
| --- | --- |
| $10-$13 | The controllers : up, down, left, right and the trigger, from bit 0. 1 is pushed |
| $14-$17 | The keypad's columns, from the right. Bit 0 is the top |
| $1C-$1F | The knobs |
