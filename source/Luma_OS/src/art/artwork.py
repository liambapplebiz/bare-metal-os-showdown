"""Generate artwork and glyph data for the bootable image. No host fonts or
image inputs are used. This module runs from build.py after compiling raster.c."""
import re
import struct
from ink import Canvas
from landscape import daybreak, meteor
from lettering import build_fonts
from icons import icons_raw, symbol, pointer, small, status_icons

def packed(data):
    # Coverage masks consist mostly of long 0 and 255 runs. Literal packets
    # have bit 7 clear. Repeated byte packets have bits 7 and 6 = 10 or 11.
    out=bytearray(struct.pack("<I",len(data)))
    start=0
    def literals(a,b):
        for i in range(a,b,128):
            n=min(128,b-i)
            out.append(n-1)
            out.extend(data[i:i+n])
    for match in re.finditer(b"\x00{3,66}|\xff{3,66}",data):
        a,b=match.span()
        literals(start,a)
        out.append((192 if data[a] else 128) | (b-a-3))
        start=b
    literals(start,len(data))
    return out

def generate(out):
    asm=["bits 32","section .rodata align=64"]
    def add(name,buf):
        file=out/(name+".bin")
        file.write_bytes(buf)
        asm.extend(["align 16","global art_"+name,"art_"+name+":",
                    '    incbin "'+file.as_posix()+'"'])
        print("  %-12s %9s bytes" % (name,format(len(buf),",")),flush=True)
    add("day",daybreak().raw(2.35))
    add("meteor",meteor().raw())
    tiles=icons_raw()
    add("icons",tiles)
    mark=Canvas(132,132,6)
    symbol(mark)
    add("mark",mark.raw())
    add("small",small(tiles,mark.raw()))
    add("status",status_icons())
    cursor=Canvas(56,56,6)
    pointer(cursor)
    add("cursor",cursor.raw())
    fonts=build_fonts()
    assert len(fonts)<6*1024**2
    add("font",packed(fonts))
    asm.append("section .note.GNU-stack noalloc noexec nowrite progbits")
    (out/"art.asm").write_text("\n".join(asm)+"\n",encoding="ascii")
