#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Astrocade in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

import time
from control import *

NAME = "the Astrocade"
GREETING = "ASTROCADECONTROL"
ROMS = "bally-astrocade"
HAS = "try sound network profile regs load"
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM","IFF" ]
FLAGS = ("AF","SZ5H3PNC")
START_DIRECTORY = "/software/bally-astrocade"
LOAD_AT = None

def Cartridge(link):
    where,title = [ bytes.fromhex(h).decode("latin-1") for h in (link.Command("CART") + " ").split(" ")[:2] ]
    print("{0} : {1}".format(where,title) if where else "There is none in")

#
#       The switches : the controller, 1 to 4, then U D L R for the ways it goes and T for its trigger. K is the keypad, with what is on the key :
#       KU and KD are its arrows, and KH is CH. Those joined with + go together, and :2 holds them for 2 seconds.
#
LETTERS = "UDLRT"
KEYS = [ "%/X-+=","DH963.","US8520","CR741E" ]

def PressPads(link,text):
    names,_,seconds = text.upper().partition(":")
    pads,columns = [ 0 ] * 4,[ 0 ] * 4
    for name in (names.replace("K+","K&").split("+")):                          # (K+ is a key.)
        name = name.replace("&","+")
        column = [ n for n in range(4) if name[:1] == "K" and len(name) == 2 and name[1] in KEYS[n] ]
        if column: columns[column[0]] |= 1 << KEYS[column[0]].index(name[1])
        elif len(name) == 2 and name[0] in "1234" and name[1] in LETTERS: pads[int(name[0]) - 1] |= 1 << LETTERS.index(name[1])
        else: raise ControlError("pad : 1 to 4 and one of U D L R T, or K and a key, one of " + "".join(KEYS))
    def Hold(p,c):
        for n in range(4): link.Command("PAD",n,"{0:X}".format(p[n]));link.Command("KEYPAD",n,"{0:X}".format(c[n]))
    Hold(pads,columns)
    end = time.time() + (float(seconds) if seconds else 0.15)
    while time.time() < end:
        time.sleep(min(5,max(0,end - time.time())))
        link.Command("STATUS")                                                  # (Or the board would think that it had gone.)
    Hold([ 0 ] * 4,[ 0 ] * 4)
    time.sleep(0.1)

CONSOLES = [ "1978","1977","library" ]

@Command("console [1978 | 1977 | library]","which console it is, or change it, and restart","media",(0,1))
def Console(link,storage,words,args):
    if words and words[0].lower() not in CONSOLES: raise ControlError("console : " + ", ".join(CONSOLES))
    print(bytes.fromhex(link.Command("CONSOLE",*[ CONSOLES.index(w.lower()) for w in words ])).decode("latin-1"))

@Command("resetkey","press the console's RESET button","machine")
def ResetKeyCommand(link,storage,words,args):
    link.Command("RESETKEY")

@Command("knob <controller> <n>","turn a controller's knob to n, 0 to 255 : less is to the right","input",(2,2))
def KnobCommand(link,storage,words,args):
    link.Command("KNOB",int(words[0]) - 1,"{0:X}".format(int(words[1])))

@Command("type <text>","type it on the keypad, as BASIC has it : \\n is RETURN, and {RUN} is the word","input",(1,1))
def TypeCommand(link,storage,words,args):
    link.Command("TYPE",words[0].replace("\\n","\n").encode("latin-1").hex())

@Command("cart [name | -]","what cartridge is in, or change it, and restart","media",(0,1))
def Cart(link,storage,words,args):
    if words:
        link.Command("START",*([] if words[0] in ("-","none") else [ Name(words[0]) ]),timeout = 60)
        time.sleep(0.5)
    Cartridge(link)

@Command("start <file | ->","put in a cartridge that is on the storage (- takes it out), and restart","media",words = (1,1))
def StartCommand(link,storage,words,args):
    link.Command("START",*([ Name(words[0]) ] if words[0] != "-" else []),timeout = 60)
    time.sleep(0.5)
    Cartridge(link)

@Command("pad <switches> ...","press switches, one after another : 1U is the first controller up (U D L R, and T for its trigger), and K7 the keypad's 7. Those joined with + go together, and 1U:2 is 2 seconds","input",words = (1,MANY))
def PadCommand(link,storage,words,args):
    for switches in words: PressPads(link,switches)

def SpeedName(n): return "Flat out" if n == 0 else "{0} times real speed".format(n / 100)  # (It is in hundredths here)

@Command("cores [seconds] [speed]","what each core is doing (default : 10 seconds, real speed)",words = (0,2))
def CoresCommand(link,storage,words,args):
    Measure(link,float(words[0]) if words else 10,int(float(words[1]) * 100) if len(words) > 1 else 100,True)

@Command("speed [n]","show or set the speed : 0.25 to 16 times, 0 flat out",words = (0,1))
def SpeedCommand(link,storage,words,args):
    n = int(link.Command("SPEED",*["{0:X}".format(int(float(w) * 100)) for w in words]),16)
    print(SpeedName(n))
