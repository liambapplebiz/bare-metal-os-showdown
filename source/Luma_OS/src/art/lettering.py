"""Luma Sans. Stroked outlines in a 100-unit em. Individual contours share
an x height of 48, ascender of 68 and a 78-unit baseline. The narrow
terminal cut has different forms for ambiguous characters."""
from functools import lru_cache
import struct
from ink import Canvas, curves, png

# Width between outer stroke centers, paths, and optional solid dots.
GLYPHS={
' ': (14,""),
'A': (55,"M0 78 L27 12 29 12 55 78 M9 57 L46 57"),
'B': (45,"M0 78 L0 12 23 12 C48 12 48 43 24 43 L0 43 M24 43 C52 43 52 78 24 78 L0 78"),
'C': (50,"M50 21 C33 2 0 9 0 45 C0 79 31 88 50 69"),
'D': (50,"M0 12 L17 12 C61 12 61 78 17 78 L0 78 Z"),
'E': (41,"M41 12 L0 12 0 78 41 78 M0 43 L35 43"),
'F': (40,"M0 78 L0 12 40 12 M0 44 L34 44"),
'G': (53,"M51 22 C34 1 0 11 0 45 C0 83 36 85 53 70 L53 47 32 47"),
'H': (48,"M0 12 L0 78 M48 12 L48 78 M0 44 L48 44"),
'I': (0,"M0 12 L0 78"),
'J': (37,"M37 12 L37 57 C37 85 5 84 0 66"),
'K': (47,"M0 12 L0 78 M45 12 L0 56 M20 37 L47 78"),
'L': (39,"M0 12 L0 78 39 78"),
'M': (60,"M0 78 L0 12 2 12 30 67 58 12 60 12 60 78"),
'N': (49,"M0 78 L0 12 1 12 48 78 49 78 49 12"),
'O': (56,"M28 11 C66 11 66 79 28 79 C-10 79 -10 11 28 11 Z"),
'P': (44,"M0 78 L0 12 22 12 C51 12 51 52 22 52 L0 52"),
'Q': (56,"M28 11 C66 11 66 79 28 79 C-10 79 -10 11 28 11 Z M37 62 L57 82"),
'R': (45,"M0 78 L0 12 23 12 C51 12 51 50 23 50 L0 50 M23 50 L45 78"),
'S': (44,"M42 21 C34 8 4 7 2 26 C0 49 46 38 44 61 C43 82 11 84 0 69"),
'T': (49,"M0 12 L49 12 M24.5 12 L24.5 78"),
'U': (47,"M0 12 L0 53 C0 87 47 87 47 53 L47 12"),
'V': (54,"M0 12 L26 78 28 78 54 12"),
'W': (76,"M0 12 L17 78 19 78 37 17 39 17 57 78 59 78 76 12"),
'X': (48,"M0 12 L48 78 M48 12 L0 78"),
'Y': (50,"M0 12 L25 50 50 12 M25 50 L25 78"),
'Z': (46,"M1 12 L45 12 0 78 46 78"),
'a': (38,"M3 35 C14 26 38 26 38 45 L38 78 M38 50 C10 47 0 53 0 66 C0 85 35 83 38 63"),
'b': (42,"M0 9 L0 78 M0 54 C0 22 42 20 42 54 C42 88 0 86 0 54"),
'c': (37,"M37 36 C24 22 0 29 0 54 C0 79 24 86 37 72"),
'd': (42,"M42 9 L42 78 M42 54 C42 22 0 20 0 54 C0 88 42 86 42 54"),
'e': (41,"M38 71 C25 85 0 80 0 54 C0 22 42 19 41 53 L1 53"),
'f': (26,"M9 78 L9 24 Q9 7 27 10 M0 31 L25 31"),
'g': (42,"M42 30 L42 73 C42 99 18 103 4 92 M42 53 C42 22 0 21 0 53 C0 85 42 84 42 53"),
'h': (39,"M0 9 L0 78 M0 52 C0 24 39 20 39 49 L39 78"),
'i': (0,"M0 30 L0 78",[(0,12,5.5)]),
'j': (4,"M4 30 L4 81 Q4 99 -9 97",[(4,12,5.5)]),
'k': (37,"M0 9 L0 78 M36 30 L0 63 M16 49 L37 78"),
'l': (0,"M0 9 L0 78"),
'm': (65,"M0 30 L0 78 M0 50 C0 25 32 20 32 48 L32 78 M32 50 C32 25 65 20 65 48 L65 78"),
'n': (39,"M0 30 L0 78 M0 52 C0 24 39 20 39 49 L39 78"),
'o': (43,"M21.5 29 C50.5 29 50.5 79 21.5 79 C-7.5 79 -7.5 29 21.5 29 Z"),
'p': (42,"M0 30 L0 97 M0 54 C0 22 42 20 42 54 C42 88 0 86 0 54"),
'q': (42,"M42 30 L42 97 M42 54 C42 22 0 20 0 54 C0 88 42 86 42 54"),
'r': (24,"M0 30 L0 78 M0 54 Q1 29 24 29"),
's': (34,"M33 36 C23 25 1 28 1 42 C1 57 35 49 34 66 C34 81 9 83 0 72"),
't': (25,"M9 16 L9 64 Q9 81 25 77 M0 31 L24 31"),
'u': (39,"M39 30 L39 78 M39 56 C39 84 0 88 0 59 L0 30"),
'v': (41,"M0 30 L20 78 21 78 41 30"),
'w': (63,"M0 30 L15 78 16 78 31 32 32 32 47 78 48 78 63 30"),
'x': (38,"M0 30 L38 78 M38 30 L0 78"),
'y': (41,"M0 30 L20 78 M41 30 L18 85 Q14 98 3 97"),
'z': (35,"M1 30 L35 30 0 78 35 78"),
'0': (44,"M22 11 C52 11 52 79 22 79 C-8 79 -8 11 22 11 Z"),
'1': (24,"M0 28 L23 12 23 78"),
'2': (43,"M1 28 C6 4 43 6 42 30 C42 46 16 56 0 76 L0 78 43 78"),
'3': (43,"M1 25 C8 5 42 7 41 28 Q41 43 20 43 M16 43 C52 39 50 79 21 79 Q5 79 0 65"),
'4': (48,"M38 78 L38 12 34 12 0 57 0 60 48 60"),
'5': (42,"M39 12 L6 12 3 42 C16 33 42 35 42 57 C42 83 8 85 0 67"),
'6': (44,"M42 23 C29 2 0 9 0 48 C0 68 8 79 23 79 C51 79 51 37 23 37 Q7 37 1 55"),
'7': (44,"M0 12 L44 12 44 14 13 78"),
'8': (44,"M22 43 C49 43 49 11 22 11 C-5 11 -5 43 22 43 C52 43 52 79 22 79 C-8 79 -8 43 22 43"),
'9': (44,"M2 67 C15 88 44 81 44 42 C44 22 36 11 21 11 C-7 11 -7 53 21 53 Q37 53 43 35"),
'.': (3,"",[(1.5,75,6)]),
',': (5,"M5 74 Q5 83 0 89",[(5,75,5.4)]),
':': (5,"",[(2.5,35,5.8),(2.5,73,5.8)]),
';': (5,"M5 73 Q5 83 0 89",[(5,73,5.5),(5,35,5.8)]),
'!': (4,"M2 12 L2 56",[(2,75,6)]),
'?': (38,"M0 26 C3 5 38 6 38 26 C38 42 18 42 18 57",[(18,75,6)]),
'"': (17,"M0 11 L0 29 M17 11 L17 29"),
"'": (1,"M0 11 L0 29"),
chr(96): (12,"M0 6 L12 17"),
'(': (16,"M16 6 C-5 26 -5 73 16 94"),
')': (16,"M0 6 C21 26 21 73 0 94"),
'[': (16,"M16 7 L0 7 0 92 16 92"),
']': (16,"M0 7 L16 7 16 92 0 92"),
'{': (22,"M22 7 C2 7 21 47 0 49 C21 51 2 92 22 92"),
'}': (22,"M0 7 C20 7 1 47 22 49 C1 51 20 92 0 92"),
'|': (3,"M1.5 4 L1.5 94"),
'+': (43,"M0 50 L43 50 M21.5 28 L21.5 72"),
'-': (25,"M0 51 L25 51"),
'_': (43,"M0 90 L43 90"),
'=': (42,"M0 39 L42 39 M0 58 L42 58"),
'*': (32,"M16 13 L16 44 M1 20 L31 37 M31 20 L1 37"),
'<': (38,"M38 28 L0 50 38 72"),
'>': (38,"M0 28 L38 50 0 72"),
'/': (27,"M0 89 L27 7"),
'\\': (27,"M27 89 L0 7"),
'^': (35,"M0 35 L17 11 35 35"),
'~': (44,"M0 54 C10 32 32 65 44 43"),
'#': (49,"M17 12 L8 78 M41 12 L32 78 M3 33 L49 33 M0 57 L46 57"),
'$': (43,"M42 24 C34 10 2 12 2 29 C2 49 44 39 43 60 C43 78 13 81 0 66 M22 4 L22 87"),
'%': (61,"M8 78 L53 12 M11 11 C-4 11 -4 38 11 38 C26 38 26 11 11 11 Z M50 52 C35 52 35 79 50 79 C65 79 65 52 50 52 Z"),
'&': (54,"M54 78 L16 39 C-9 10 38 1 38 23 C38 42 0 41 0 62 C0 88 44 85 52 47"),
'@': (76,"M55 81 C34 96 0 81 0 48 C0 0 74 -5 76 44 C77 70 51 77 51 60 L51 32 M51 45 C51 20 22 27 22 48 C22 73 51 73 51 45"),
}
MONO={
    '0': (40,"M20 11 C47 11 47 79 20 79 C-7 79 -7 11 20 11 Z",[(20,45,6)]),
    '1': (37,"M2 26 L20 12 20 78 M1 78 L37 78"),
    'I': (34,"M0 12 L34 12 M17 12 L17 78 M0 78 L34 78"),
    'i': (30,"M0 30 L15 30 15 78 M0 78 L30 78",[(15,12,5.4)]),
    'l': (29,"M0 9 L11 9 11 64 Q11 78 26 78 L29 78"),
    'j': (27,"M6 30 L24 30 24 78 Q24 97 0 97",[(24,12,5.5)]),
    'r': (34,"M0 30 L0 78 M0 56 Q3 23 34 31"),
    'm': (43,"M0 30 L0 78 M0 45 C0 27 21.5 22 21.5 44 L21.5 78 M21.5 45 C21.5 27 43 22 43 44 L43 78"),
}
SIZES=[*range(11,19),20,22,24,26,28,32,36,40,48,56,64,72,80,96]
assert set(GLYPHS)==set(map(chr,range(32,127)))

@lru_cache(None)
def contours(d):
    return curves(d)

def glyph(ch,sz,style,samples=None):
    form=(MONO.get(ch) if style==2 else None) or GLYPHS[ch]
    wide,path=form[:2]
    mono=style==2
    bold=style==1
    stroke=(11 if bold else 8 if style==2 else 6.5 if style==3 else 8.2)
    if ch in "@%#&$":stroke*=.85
    if ch in "()[]/\\{}":stroke*=.88
    if sz<=16:stroke+=.2+(16-sz)*.20
    if sz>36 and style==0:stroke-=.45
    stroke=stroke*sz/100
    unit=sz/100
    pad=20 if not bold else 22
    if ch in 'ilIj':pad+=3
    if ch in 'ftrvwxzys':pad-=2.5
    if ch in 'VACGTWYKX':pad-=2
    if ch in '.,:/\\|;':pad+=2
    if ch in '0192345678':pad=63-wide
    if ch in " ":pad=17
    advance=(sz*3+2)//5 if mono else round((wide+pad)*unit)
    width=wide*unit
    if mono:width=min(width,advance-stroke-max(.7,sz*.066))
    if sz<=22:
        width=min(width,advance-stroke-.82)
        # Align stems to the sampling grid without quantizing the curves.
        if wide and width>2.5 and ch in "abdhknpquHENMKFPLRUTI":
            width=round(width)
    x0=(advance-width)*.5
    if ch=="1" and not mono:x0-=sz*.061
    yi=round(sz*.78*2)*.5
    cap=round(sz*.12*2)*.5
    xh=round(sz*.30*2)*.5
    def snap(t):
        if sz>=25:return t
        near=round(t-stroke*.5)+stroke*.5
        return t*.40+near*.60
    if sz<=22:
        if ch in "ijIlhknpqHENMKFLPRb":x0=snap(x0)
        if ch in "du":x0=snap(x0+width)-width
        if ch in "ilI" and stroke<1.6:x0=int(advance*.5)+.5 if advance%2 else advance*.5-.30
    asc=ch.isupper() or not ch.isalpha()
    def tr(x,y):
        xx=x0+(x*width/wide if wide else 0)
        if not asc and y>=28:yy=xh+(y-30)*(yi-xh)/48
        else:yy=cap+(y-12)*(yi-cap)/66
        return xx+2,yy+2
    c=Canvas(advance+4,sz+5,samples or (8 if sz<22 else 5 if sz<42 else 3))
    for p in contours(path):
        c.line([tr(x,y) for x,y in p],stroke,"ffffff")
    if len(form)==3:
        for x,y,r in form[2]:
            xx,yy=tr(x,y)
            c.disc(xx,yy,max(r*unit,stroke*.64),"ffffff")
    return advance,c.raw()[3::4]

def build_fonts():
    buf=bytearray(4*97*4)
    for sty,sizes in enumerate([SIZES,SIZES,range(11,19),(56,64,72,80,96)]):
        for sz in sizes:
            here=len(buf)
            struct.pack_into("<I",buf,(sty*97+sz)*4,here)
            buf+=bytes(95*8)
            for i in range(95):
                ch=chr(32+i)
                if sty==3 and ch not in "0123456789: apm":continue
                adv,mask=glyph(ch,sz,sty)
                struct.pack_into("<IBBBB",buf,here+i*8,len(buf),adv,adv+4,sz+5,0)
                buf+=mask
    return bytes(buf)

def proof():
    w,h=1040,616
    preview=bytearray(b"\x32\x1b\x11\xff"*w*h)
    def write(x,y,s,sz,sty):
        for ch in s:
            a,v=glyph(ch,sz,sty)
            for j in range(sz+5):
                for i in range(a+4):
                    d=((y+j)*w+x+i)*4;t=v[(a+4)*j+i]
                    for k,tone in enumerate((255,249,243)):
                        preview[d+k]=round(preview[d+k]+(tone-preview[d+k])*t/255)
            x+=a
    for j,sz in enumerate([11,12,13,14,15,16,17,18]):
        write(24,15+j*27,"Luma OS   Applications  Window  Help   Wed, Dec 16   10:43 PM",sz,0)
        write(575,15+j*27,"Luma OS   Window  View   12:48   Quit",sz,1)
    for j,sz in enumerate([13,14,15,16]):
        write(24,250+j*26,"astra@luma:~ $  1234567890   echo 'Hello, World!'    /etc/ABC    []  {}  $%^&*()?+_-=",sz,2)
    write(24,380,"Luma",72,1);write(273,380,"12:48",80,3);write(588,400,"The quick brown fox",36,0)
    write(24,473,"ABCDEFGHIJKLMNOPQRSTUVWXYZ   1234567890",32,1)
    write(24,525,"abcdefghijklmnopqrstuvwxyz   0123456789",32,0)
    write(24,576,"A clean start. Go from the dock to any app. Ctrl + Space opens Search.",20,0)
    png("build/type.png",w,h,preview)
