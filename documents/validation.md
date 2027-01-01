# What was tried

1st January 2027, on the PC unless it says otherwise. No real one was there to compare it with.

## The tests

`python3 source/tests/astrocade/run.py` : 136 checks, none wrong. `development/tests.md` says what they are.

## Against MAME

**All 24 cartridges, and the console with none, had the same picture as MAME 0.289, pixel for pixel**, on their menus, after 400 frames.

With a game started by the same keys in both, after 780 frames, 6 were the same and the others 97.6% to 99.9%. What differed is what was moving, as the two weren't stopped at the same moment.

## Programs

Each cartridge was started, with a game chosen on the keypad, and its picture looked at. They all played, or asked for something. A program was typed into Bally BASIC, and it ran.

Muncher, Galaxian, Astro Battle, Bally Pinball, Artillery Duel, Seawolf, Football, Baseball, Blackjack and Gunfight were seen playing.

## On Windows

It was run with Wine. Galaxian, Muncher, Bally Pinball and Football, being played, had the same picture as on Linux, dot for dot.

## On the board

Full speed, with every field drawn : 60.0 a second. It takes about 9% of core 0. Galaxian was played there, and a line of BASIC typed, which worked.
