# Using it

It is a Bally Professional Arcade, or Astrocade : a Z80 at 1.79MHz, 160 x 102 pixels in 4 of 256 colours on each side, three tones and noise, four controllers and a keypad. It needs a ROM : `roms.md`.

## Playing

1. Put a cartridge in, with "Cartridge" in the menu (Ctrl-F11), or leave it empty for Gunfight, Checkmate, the calculator and Scribbling, which are built in.
2. Press the number of the game on the menu.
3. Most ask how many players, how hard, or how long. Press a number. If it waits, as it might have more digits, press `=`, which is also **Return on the numeric keypad**.
4. To choose another, press the console's RESET button, which is **Delete** or **Backspace**.

The knob and the trigger can choose too : turn it until the number is right, and pull the trigger.

## The controllers

Each is a pistol grip with a trigger. The knob on top goes eight ways, and **turns**, and stays where it is left.

| | First | Second |
| --- | --- | --- |
| Up, down, left, right | The arrow keys | `I` `K` `J` `L` |
| The trigger | Space | `;` |
| Turn left, right | `Z` `X` | `U` `O` |

They go by where the keys are, not what is on them.

**Gamepads** are the first to the fourth controllers. The left stick or the pad moves it, and the bottom button is the trigger. The right stick and the shoulders turn the knob.

## The keypad

| | | | |
| --- | --- | --- | --- |
| `C` : C | Page Up : the up arrow | Page Down : the down arrow | `\` : % |
| `R` : MR | `S` : MS | `H` : CH | `/` : divide |
| `7` | `8` | `9` | `*` : times, on the numeric keypad |
| `4` | `5` | `6` | `-` |
| `1` | `2` | `3` | `+`, on the numeric keypad |
| `E` : CE | `0` | `.` | `=` |

## BASIC

When a cartridge with "BASIC" in its name is put in, the PC's keyboard types what is on its keys, and "Keyboard" in the menu becomes "BASIC". On the real one each letter is two keys of the keypad.

**BASIC doesn't know all of its words by their letters.** Those on the keypad are Ctrl and a letter :

| | | | |
| --- | --- | --- | --- |
| Ctrl-R : RUN | Ctrl-L : LIST | Ctrl-P : PRINT | Ctrl-U : INPUT |
| Ctrl-F : FOR | Ctrl-T : TO | Ctrl-S : STEP | Ctrl-N : NEXT |
| Ctrl-G : GOTO | Ctrl-O : GOSB | Ctrl-E : RETN | Ctrl-I : IF |
| Ctrl-D : RND | Ctrl-B : BOX | Ctrl-K : LINE | Ctrl-C : CLEAR |
| Ctrl-X : +10 | | | |

Backspace is ERASE then, so the console's RESET is only Delete. The first controller is still the arrow keys, but it has no trigger or knob. Cassettes don't work.

## On a PC

```
make -C source/astrocade emulator
build/astrocade -cart galaxian.bin
```

It needs a C compiler, CMake and SDL3. `build/astrocade --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-console <name>` | `1978`, `1977` or `library` : which ROM |
| `-memory` | 44K more memory |
| `-start <file>` | A cartridge on the storage |
| `-cart <file>` | The same, from anywhere on the PC. `-load` does it too |
| `-load <file>@<address>` | Any file, put in memory at that address, in hexadecimal |
| `-speed <n>` | Times real speed, 0.25 to 16. 0 is flat out |
| `-mute` | No sound |
| `-hold <switch>@<from>-<to>` | Hold a switch, from one time to another in milliseconds. `1U` is the first controller up (`U D L R`, and `T` its trigger), and `K7` the keypad's 7 (`KU` and `KD` are its arrows, and `KH` is CH) |
| `-knob <n>@<value>` | Where a controller's knob is, 0 to 255 |
| `-type <text>` | Type it, for BASIC. `\n` is RETURN, `\w` waits a second, and `{RUN}` is the word |
| `-debug` | Start in the debugger |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Cartridges

"Cartridge", in the menu, lists them. RETURN starts one. A letter goes to the next name that starts with it. ESC closes the list. They are plain copies of the ROM, `.bin`, `.rom` or `.bal`. A file in red isn't one, and it says why.

It looks in `/software/bally-astrocade` first. The last one chosen here is in again the next time, until "Take it out".

## The emulator's own keys

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Delete, Backspace | The console's RESET button |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Restart, as if it was turned off and on |

## The menu

Arrow keys move and change, and RETURN chooses. The console stops while it is open. What you choose is kept in `astrocade.cfg`, which is in `/software/bally-astrocade` on the board.

- **Console** : which ROM it has. It turns off and on when this changes. Those that there is no ROM for are missed out.
- **Memory** : 4K, or 48K, as a box on the back gave it. It turns off and on.
- **Speed** : of everything. It isn't kept.
- **Keyboard** : the keypad, or BASIC's.

## The debugger

It shows the registers, the program and memory. `LN` is the line of the picture that it is on, `IL` the line of the next interrupt, `MG` how the magic is set and `IC` the intercept (`development/hardware.md`).

| | |
| --- | --- |
| F1 | Restart |
| F2 | Go back to where it is |
| F5, Escape, Scroll Lock | Run |
| F7 | One instruction |
| F8 | The same, but all of a routine that it calls |
| F9 | A breakpoint, or none |
| 0-9, A-F | The program's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab | The picture, while it is held |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts cartridges, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
