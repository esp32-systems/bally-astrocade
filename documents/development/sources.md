# Sources

| Source | |
| --- | --- |
| The console's ROM | How the hardware is used |
| MAME : `astrohome.cpp`, `astrocde_v.cpp`, `sound/astrocde.cpp`, `bus/astrocde` | The ports, the magic, the lines, the colours, the sound's counters, the keypad and what BASIC has on it, and the multi-cartridges. Facts only : none of its code is used |

`hardware.md` has what they said.

## Code from the owner's other projects

| | |
| --- | --- |
| `z80` | From `sam-coupe` |
| `astrocade` | The shape is `fairchild-channel-f`'s `channelf`. The machine, the picture and the sound chip are new |
| The others | From `fairchild-channel-f` |

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | From the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
