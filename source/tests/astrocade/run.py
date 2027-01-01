#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Tests the console, with ROMs and cartridges of its own.
#       Date :      1st January 2027
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py
#
#       It needs none of Bally's code. It makes ROMs that are Z80 programs, runs build/astrocade with each, and looks at the memory, the picture
#       and the sound that it leaves. Exits 1 if anything is wrong.
#
import math,os,struct,subprocess,sys,tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
PROGRAM = os.path.join(ROOT,"build/astrocade")
CLOCK,FRAME = 1789772.5,29802.5
ROMS = { "1978":"astro.bin","1977":"bioswhit.bin","library":"ballyhlc.bin" }
RESULTS = 0x4F00                                                                # Under the picture
wrong = checks = 0

def Check(what,ok,seen = ""):
    global wrong,checks
    checks += 1
    if not ok: wrong += 1;print("Wrong : {0} {1}".format(what,seen))

#
#       Pieces of Z80 program.
#
def W(n):           return [ n & 255,n >> 8 ]
def OUT(port,d):    return [ 0x3E,d,0xD3,port ]                                 # LD A,n ; OUT (n),A
def IN(port,to):    return [ 0xDB,port,0x32 ] + W(to)                           # IN A,(n) ; LD (nn),A
def PUT(a,d):       return [ 0x3E,d,0x32 ] + W(a)                               # LD A,n ; LD (nn),A
def COPY(a,to):     return [ 0x3A ] + W(a) + [ 0x32 ] + W(to)
START = [ 0xF3,0x31 ] + W(0x5000)                                               # DI ; LD SP,5000
STOP = [ 0x18,0xFE ]                                                            # JR to itself

def ROM(code,handler = None):                                                   # The handler is at 0100, and its vector at 0200
    rom = bytearray(b"\xEE" * 0x2000)
    assert len(code) <= 0x100 or handler is None,len(code)
    rom[:len(code)] = bytes(code)
    if handler is not None: rom[0x100:0x100 + len(handler)] = bytes(handler);rom[0x200:0x202] = bytes(W(0x100))
    return bytes(rom)

class Result: pass

def Run(rom,frames = 20,*options,cartridge = None,console = "1978"):
    with tempfile.TemporaryDirectory() as work:
        roms = os.path.join(work,"systems/roms/bally-astrocade")
        os.makedirs(roms)
        open(os.path.join(roms,"astro.bin"),"wb").write(rom)
        if console != "1978": open(os.path.join(roms,ROMS[console]),"wb").write(rom[:0x1FFF] + b"\x77")
        dump,shot,sound,cart = [ os.path.join(work,n) for n in ("dump","shot","sound","c.bin") ]
        if cartridge is not None: open(cart,"wb").write(cartridge);options = options + ("-start","/c.bin")
        p = subprocess.run([ PROGRAM,"-storage",work,"-headless","-console",console,"-speed","0","-frames",str(frames),"-dump",dump,"-screenshot",shot,
                             "-samples",sound,*options ],stdin = subprocess.DEVNULL,stdout = subprocess.PIPE,stderr = subprocess.STDOUT,timeout = 60,
                           env = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy"))
        r = Result()
        r.log,r.code = p.stdout.decode(),p.returncode
        if p.returncode != 0: return r
        data = open(shot,"rb").read();r.picture = data[data.index(b"255\n") + 4:]
        r.memory = open(dump,"rb").read()
        r.sound = struct.unpack("<{0}h".format(os.path.getsize(sound) // 2),open(sound,"rb").read())[::2]
    return r

def RGB(c):                                                                     # What colour a byte is
    y,angle = (c & 7) * 2 / 15,(c >> 3) * math.pi / 16
    ry,by = (0.75 * math.sin(angle),1.15 * math.cos(angle)) if c > 7 else (0,0)
    return [ min(255,max(0,int(v * 255))) for v in (ry + y,(y - 0.299 * (ry + y) - 0.114 * (by + y)) / 0.587,by + y) ]

def At(r,x,line):                                                               # x in fine pixels, and a television's line
    p = ((line * 3 + 1) * 1280 + 200 + x * 5 // 2 + (1 if x % 2 == 0 else 1)) * 3
    return r.picture[p:p + 3]

def Is(r,x,line,colour): return all(abs(a - b) < 3 for a,b in zip(At(r,x,line),RGB(colour)))

# *******************************************************************************************

COLOURS = [ 0x07,0x52,0xA4,0xF6,0x01,0x33,0x8D,0xCF ]                           # The right's, then the left's

def Pictures():
    for fine in (0,1):
        code = START + [ v for i,c in enumerate(COLOURS) for v in OUT(i,c) ] + OUT(8,fine) + OUT(9,0x80 | 20) + OUT(10,40)
        size = 80 if fine else 40
        for row in range(3): code += PUT(0x4000 + row * size,0x1B) + PUT(0x4000 + row * size + size - 1,0xE4)
        r = Run(ROM(code + STOP))
        name = "fine" if fine else "ordinary"
        width = 1 if fine else 2
        for line in (22,22 + 2 * (2 - fine)):
            for i in range(4):
                Check("{0} : left, pixel {1} of line {2}".format(name,i,line),Is(r,16 + i * width,line,COLOURS[4 + i]),At(r,16 + i * width,line).hex())
                Check("{0} : right, pixel {1} of line {2}".format(name,i,line),Is(r,336 - width * (4 - i),line,COLOURS[3 - i]),At(r,336 - width * (4 - i),line).hex())
        Check(name + " : where the sides meet",Is(r,16 + 159,30,COLOURS[4]) and Is(r,16 + 160,30,COLOURS[0]))
        Check(name + " : the border",all(Is(r,x,line,COLOURS[c]) for x,line,c in ((2,100,6),(350,100,2),(2,5,6),(200,21,2),(15,22,6),(336,22,2))))
        Check(name + " : where the picture ends",Is(r,200,61,COLOURS[0]) and Is(r,200,62,COLOURS[2]))
    r = Run(ROM(START + [ 0x21 ] + W(0x80) + [ 0x01 ] + W(0x080B) + [ 0xED,0xB3 ] + OUT(9,0) + STOP + [ 0xEE ] * 200)[:0x80] + bytes(COLOURS) + b"\xEE" * (0x2000 - 0x88))
    Check("OTIR sets all eight colours, the last first",Is(r,200,50,COLOURS[7]) and Is(r,2,50,COLOURS[3]))

def Flop(d): return (d >> 6) | (d >> 2 & 0x0C) | (d << 2 & 0x30) | (d << 6 & 0xC0)

def Magic():
    def Do(how,writes,before = 0,expand = 0):                                   # The same thing that it should do, and what it did
        code = START + OUT(0x19,expand) + [ v for i in range(len(writes)) for v in PUT(0x4000 + i,before) ] + OUT(0x0C,how) + [ 0xDB,8 ]
        code += [ v for i,d in enumerate(writes) for v in PUT(i,d) ] + IN(8,RESULTS) + IN(8,RESULTS + 1)
        r = Run(ROM(code + STOP),5)
        return list(r.memory[0x4000:0x4000 + len(writes)]),r.memory[RESULTS],r.memory[RESULTS + 1]
    data = [ 0x1B,0xC6,0x93,0x00 ]
    for shift in range(4):
        want = [ (((a << 8) | b) >> (2 * shift)) & 255 for a,b in zip([ 0 ] + data,data) ]
        got = Do(shift,data)[0];Check("shifted by {0}".format(shift),got == want,got)
        got = Do(shift | 0x40,data)[0];Check("shifted by {0} and turned over".format(shift),got == [ Flop(d) for d in want ],got)
    want = [ 0 ] * 8
    for i,d in enumerate([ 0xA5,0xA5,0x3C,0x3C ]):
        bits = (d >> 4) if i % 2 == 0 else d & 15
        want[i] = sum(((2 if bits >> b & 1 else 1)) << (2 * b) for b in range(4))
    got = Do(8,[ 0xA5,0xA5,0x3C,0x3C ],0,0x09)[0];Check("expanded",got == want[:4],got)
    square = [ 0x1B,0xC6,0x93,0x2D ]
    rows = [ [ d >> (6 - 2 * i) & 3 for i in range(4) ] for d in square ]
    want = [ 0 ] * 4 + [ sum(rows[j][i] << (2 * j) for j in range(4)) for i in range(4) ]
    got = Do(4,square + [ 0 ] * 4)[0];Check("turned on its side",got == want,got)
    got,hit,after = Do(0x10,[ 0x40,0x03 ],0x41);Check("OR",got == [ 0x41,0x43 ] and hit == 0x89 and after == 0,(got,hit,after))
    got,hit,after = Do(0x20,[ 0x41,0x30 ],0x41);Check("XOR",got == [ 0,0x71 ] and hit == 0x09 and after == 0,(got,hit,after))

def Controls():
    code = START + [ v for i in range(16) for v in IN(0x10 + i,RESULTS + i) ]
    rom = ROM(code + [ 0x18,(-len(code) - 2 + len(START)) & 255 ])
    knobs = [ w for n,v in enumerate((10,77,200,255)) for w in ("-knob","{0}@{1}".format(n + 1,v)) ]
    empty = Run(rom,20,*knobs).memory[RESULTS:RESULTS + 16]
    Check("nothing pushed, and the knobs",empty == bytes([ 0 ] * 8 + [ 255 ] * 4 + [ 10,77,200,255 ]),empty.hex())
    tests = [ (pad + "UDLRT"[bit],int(pad) - 1,1 << bit) for pad in "1234" for bit in range(5) ]
    tests += [ ("K" + letter,4 + column,1 << row) for column,letters in enumerate([ "%/X-+=","DH963.","US8520","CR741E" ]) for row,letter in enumerate(letters) ]
    with ThreadPoolExecutor(6) as pool: seen = list(pool.map(lambda t: Run(rom,20,*knobs,"-hold",t[0] + "@100-900").memory[RESULTS:RESULTS + 16],tests))
    for (name,port,bit),m in zip(tests,seen): Check("switch " + name,m == bytes(bit if i == port else v for i,v in enumerate(empty)),m.hex())

def Memory():
    places = (0x10,0x1000,0x2000,0x3FFF,0x4800,0x4FFF,0x5000,0xFFFF)
    code = START + [ v for a in places[1:] for v in PUT(a,0x5A) ] + STOP
    for console in ROMS:
        for more in (False,True):
            m = Run(ROM([ 0xF3 ] + code[4:]),5,*([ "-memory" ] if more else []),console = console).memory
            want = (0xEE,0xFF,0xFF,0x5A,0x5A) + ((0x5A,0x5A) if more else (0xFF,0xFF))
            Check("{0}, {1} : what can be written".format(console,"48K" if more else "4K"),tuple(m[a] for a in places[1:]) == want,[ hex(m[a]) for a in places ])
        Check(console + " : its own ROM",m[0x1FFF] == (0xEE if console == "1978" else 0x77))
    for size in (0x800,0x1000,0x2000):
        m = Run(ROM(code),5,cartridge = bytes([ 0x55 ]) + b"\x99" * (size - 1)).memory
        Check("a cartridge of {0}".format(size),m[0x2000] == 0x55 and m[0x2001:0x4000] == (b"\x99" * (size - 1)).ljust(0x1FFF,b"\xFF"))
    for banks in (64,128):
        cart = b"".join(bytes([ n ]) * 0x1000 for n in range(banks))
        code = START + [ v for i,n in enumerate((1,banks - 2,0,33)) for v in COPY(0x4000 - banks + n,RESULTS + 2 * i) + COPY(0x3000,RESULTS + 2 * i + 1) ] + COPY(0x2000,RESULTS + 8)
        m = Run(ROM(code + STOP),5,cartridge = cart).memory[RESULTS:RESULTS + 9]
        Check("a cartridge of {0} banks".format(banks),m == bytes([ 1,1,banks - 2,banks - 2,0,0,33,33,banks - 1 ]),m.hex())

def Interrupts():                                                               # How often, and on which line : the handler changes the colours
    handler = [ 0xF5,0x3E,0x52,0xD3,0,0xD3,4,0x21 ] + W(RESULTS) + [ 0x34,0x06,40,0x10,0xFE,0x3E,7,0xD3,0,0xD3,4,0xF1,0xFB,0xC9 ]  # 40 DJNZs are over 4 lines
    for once in (0,4):
        for line in (0,100,200):
            code = START + PUT(RESULTS,0) + OUT(0,7) + OUT(4,7) + OUT(10,0) + OUT(9,0) + [ 0x3E,2,0xED,0x47,0xED,0x5E ] + OUT(13,0) + OUT(15,line) + OUT(14,8 | once) + [ 0xFB ] + STOP
            r = Run(ROM(code,handler),100)
            Check("interrupts, line {0}{1} : how many".format(line,", for one instruction" if once else ""),r.memory[RESULTS] in (100,101),r.memory[RESULTS])
            lit = [ y for y in range(240) if Is(r,100,y,0x52) ]
            Check("and where",lit and lit[0] in (line + 22,line + 23) and len(lit) in (4,5),lit)
    code = START + PUT(RESULTS,0) + [ 0x3E,2,0xED,0x47,0xED,0x5E ] + OUT(13,0) + OUT(15,50) + OUT(14,0) + [ 0xFB ] + STOP
    Check("no interrupts",Run(ROM(code,handler),60).memory[RESULTS] == 0)

def Frequency(sound):
    s = sound[24000:]
    ups = [ i for i in range(1,len(s)) if s[i - 1] <= 0 < s[i] ]
    return 48000 * (len(ups) - 1) / (ups[-1] - ups[0]) if len(ups) > 2 else 0

def Sounds():
    for tone,(volume,level) in enumerate([ (0x16,0x0F),(0x16,0xF0),(0x15,0x0F) ]):
        for master,n in ((31,63),(100,20)):
            r = Run(ROM(START + OUT(0x10,master) + OUT(0x11 + tone,n) + OUT(volume,level) + STOP),100)
            want = CLOCK / (2 * (master + 1) * (n + 1))
            f = Frequency(r.sound);Check("tone {0}, {1} and {2}".format("ABC"[tone],master,n),abs(f / want - 1) < 0.01,(f,want))
    loud = [ max(Run(ROM(START + OUT(0x10,31) + OUT(0x11,63) + OUT(0x16,v) + STOP),60).sound[24000:]) for v in (0,5,10,15) ]
    Check("how loud",loud[0] < 3 and all(abs(loud[i] / loud[3] - i / 3) < 0.02 for i in (1,2)),loud)
    r = Run(ROM(START + OUT(0x17,0xF0) + OUT(0x15,0x20) + STOP),100);s = r.sound[24000:72000]
    Check("noise",max(s) > 1500 and len(set(s)) > 100 and 5000 < Frequency(r.sound) < 20000,(max(s),len(set(s)),Frequency(r.sound)))
    r = Run(ROM(START + OUT(0x10,100) + OUT(0x11,20) + OUT(0x16,15) + OUT(0x14,0x3F | 0xC0) + STOP),240)
    ups = [ i for i in range(24001,len(r.sound)) if r.sound[i - 1] <= 0 < r.sound[i] ];gaps = [ b - a for a,b in zip(ups,ups[1:]) ]
    low,high = CLOCK / (2 * 101 * 21),CLOCK / (2 * 38 * 21)
    Check("vibrato",abs(48000 / max(gaps) / low - 1) < 0.03 and abs(48000 / min(gaps) / high - 1) < 0.05,(min(gaps),max(gaps),low,high))

def Times():                                                                    # A count of what is done in 2 seconds
    code = START + [ 0x21,0,0,0x11,0,0 ] + [ 0x23,0x22 ] + W(RESULTS) + [ 0x18,0xFA ]  # INC HL ; LD (nn),HL ; JR : 6, 16 and 12
    m = Run(ROM(code),100).memory;n = m[RESULTS] | m[RESULTS + 1] << 8
    want = 101 * FRAME / 34                                                     # (And one for the picture)
    Check("how fast it is",abs(n / (want % 65536) - 1) < 0.001,(n,want % 65536))

def Files():
    for what,data in [ ("too short",b"\x55" * 200),("not a cartridge",b"\x54" * 2048),("isn't a size",b"\x55" * 0x2001) ]:
        r = Run(ROM(STOP),5,cartridge = data)
        Check("a file that is " + what,r.code == 1 and what in r.log,r.log[-200:])

if __name__ == "__main__":
    with ThreadPoolExecutor(6) as pool: list(pool.map(lambda test: test(),(Pictures,Magic,Controls,Memory,Interrupts,Sounds,Times,Files)))
    print("{0} checks, {1} wrong".format(checks,wrong))
    sys.exit(wrong != 0)
