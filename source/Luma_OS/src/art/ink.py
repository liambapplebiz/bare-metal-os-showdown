"""The path language and supersampled painting tools for Luma artwork."""
import ctypes as ct
from math import sin,cos,pi,hypot,ceil
from pathlib import Path
import re
import struct
import zlib

lib = ct.CDLL(str(Path("build/raster.dll").absolute()))
for name,sig in dict(begin="iiip",solid="u",paint="iffffipp",box="ffff",oval="ffff",
                     polygon="ip",stroke="ipf",finish="pf").items():
    func=getattr(lib,name)
    func.restype=None
    func.argtypes=[dict(i=ct.c_int,u=ct.c_uint,f=ct.c_float,p=ct.c_void_p)[ch] for ch in sig]

def png(path,w,h,buf):
    """Development previews of source artwork only, never used for QEMU captures."""
    def chunk(name,data):
        return struct.pack(">I",len(data))+name+data+struct.pack(">I",zlib.crc32(name+data))
    header=struct.pack(">IIBBBBB",w,h,8,6,0,0,0)
    frame=bytearray(buf)
    frame[0::4],frame[2::4]=buf[2::4],buf[0::4]
    rows=b"".join(b"\0"+frame[i:i+w*4] for i in range(0,len(frame),w*4))
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",header)
                           +chunk(b"IDAT",zlib.compress(rows,4))+chunk(b"IEND",b""))

def color(c,a=255):
    if isinstance(c,tuple):c,a=c
    if isinstance(c,str):c=int(c.lstrip("#"),16)
    return (int(max(0,min(255,a)))<<24)|(c&0xffffff)

def mix(a,b,t):
    a,b=color(a),color(b)
    return sum(round(((a>>k)&255)*(1-t)+((b>>k)&255)*t)<<k for k in (0,8,16))

def grad(x,y,u,v,*stops):return (1,x,y,u,v,stops)
def vert(y,t,*stops):return grad(0,y,0,t,*stops)
def radial(x,y,rx,ry,*stops):return (2,x,y,rx,ry,stops)
def setpaint(fill):
    if not isinstance(fill,tuple) or len(fill)==2:
        lib.solid(color(fill))
    else:
        kind,x,y,u,v,stops=fill
        n=len(stops)
        pos=(ct.c_float*n)(*(s[0] for s in stops))
        col=(ct.c_uint*n)(*(color(s[1]) for s in stops))
        lib.paint(kind,x,y,u,v,n,pos,col)

def flatten(vals):
    if isinstance(vals[0],(list,tuple)):
        return [v for pt in vals for v in pt]
    return vals

def points(coords):
    p=flatten(coords)
    return len(p)//2,(ct.c_float*len(p))(*p)

def curves(d,precision=1):
    """Absolute path commands M, L, Q, C, Z. Repeating coordinates imply L."""
    vals=re.findall(r"[MLQCZ]|-?(?:\d+(?:\.\d*)?|\.\d+)",d)
    i=0; p=[]; paths=[]
    while i<len(vals):
        op=vals[i] if vals[i] in "MLQCZ" else "L"
        if vals[i] in "MLQCZ":i+=1
        if op=="Z":
            p.append(p[0]); continue
        if op=="M" and p:paths.append(p);p=[]
        n=dict(M=1,L=1,Q=2,C=3)[op]
        ctr=[(float(vals[j]),float(vals[j+1])) for j in range(i,i+2*n,2)]
        i+=2*n
        if n==1:p+=ctr;continue
        c=[p[-1]]+ctr
        length=sum(hypot(x-u,y-v) for (x,y),(u,v) in zip(c,c[1:]))
        steps=max(5,min(100,ceil((length*precision)**.5*2)))
        for j in range(1,steps+1):
            t=j/steps
            chain=c
            for _ in range(n):
                chain=[(x+t*(u-x),y+t*(v-y)) for (x,y),(u,v) in zip(chain,chain[1:])]
            p.append(chain[0])
    if p:paths.append(p)
    return paths

class Canvas:
    def __init__(self,w,h,samples=4):
        self.w,self.h,self.ss=w,h,samples
        self.buf=ct.create_string_buffer(w*h*samples*samples*16)
        self.activate()

    def activate(self):
        lib.begin(self.w,self.h,self.ss,self.buf)

    def raw(self,noise=0.):
        self.activate()
        out=ct.create_string_buffer(4*self.w*self.h)
        lib.finish(out,noise)
        return out.raw

    def preview(self,name,noise=0.):
        png("build/"+name+".png",self.w,self.h,self.raw(noise))

    def box(self,x,y,w,h,fill):
        setpaint(fill);lib.box(x,y,w,h)

    def oval(self,x,y,rx,ry,fill):
        setpaint(fill);lib.oval(x,y,rx,ry)

    def disc(self,x,y,r,fill):
        self.oval(x,y,r,r,fill)

    def poly(self,coords,fill):
        if not coords:return
        setpaint(fill);lib.polygon(*points(coords))

    def line(self,coords,width,fill):
        if not coords:return
        setpaint(fill);lib.stroke(*points(coords),width)

    def path(self,d,fill,width=0):
        for p in curves(d):
            if width:self.line(p,width,fill)
            else:self.poly(p,fill)

    def round(self,x,y,w,h,r,fill,stroke=0):
        p=[]
        r=min(r,w*.5,h*.5)
        n=max(4,ceil(r**.5*2))
        for j,(a,b) in enumerate(((x+w-r,y+r),(x+w-r,y+h-r),(x+r,y+h-r),(x+r,y+r))):
            for i in range(n+1):
                t=pi*.5*(j-1+i/n)
                p.append((a+r*cos(t),b+r*sin(t)))
        if stroke:self.line(p+p[:1],stroke,fill)
        else:self.poly(p,fill)
