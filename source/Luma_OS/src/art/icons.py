"""Dock and shell artwork drawn in the same path language as the landscape."""
from ink import *

def tile(c,top,mid,bottom,edge=None):
    c.round(3,4,106,106,27,vert(4,110,(0,top),(.5,mid),(1,bottom)))
    c.round(4,4,104,102,26,vert(4,106,(0,top),(.55,mid),(1,bottom)))
    c.round(4.25,5,103.5,103.5,25.7,vert(5,107,(0,("ffffff",152)),(.26,("ffffff",45)),
            (.66,("ffffff",14)),(1,(edge or "120e43",75))),1.8)
    c.round(6,6,100,96,24,grad(12,15,73,63,(0,("ffffff",37)),(.68,("ffffff",0)),(1,("ffffff",0))))

def folder(c,alone=False):
    if not alone:tile(c,"76dfff","329aff","1e4fdf")
    # Folded rear leaf, document, and translucent front lip.
    c.path("M 15 82 L 15 34 Q 15 27 23 27 L 41 27 Q 45 27 48 31 L 53 36 89 36 Q 97 36 97 43 L 97 81 Q 97 89 89 89 L 23 89 Q 15 89 15 82",("123891",108))
    c.path("M 15 78 L 15 30 Q 15 23 23 23 L 41 23 Q 45 23 48 27 L 53 32 89 32 Q 97 32 97 39 L 97 78 Z",
           vert(23,76,(0,"d8faff"),(.38,"91d8ff"),(1,"89c1ff")))
    c.round(22,38,68,43,4,"1866c9")
    c.round(22,36,68,43,4,"ffffff")
    c.path("M 14 52 Q 13 46 20 46 L 91 46 Q 99 46 98 55 L 96 79 Q 96 86 87 86 L 25 86 Q 16 86 16 78 Z",
           vert(45,86,(0,"c7f6ff"),(.12,"8eeaff"),(.97,"43c6ff")))
    c.line([19,46,92,46],2,"e1faff")
    c.path("M 16 73 L 16 78 Q 16 87 25 87 L 87 87 Q 96 87 96 78 L 96 73",
           ("65eaff",167),1.4)

def console(c):
    tile(c,"405375","222f49","0e172f","8098ca")
    c.round(10,12,92,88,21,vert(12,96,(0,"263652"),(1,"0c162b")))
    c.round(10,11,92,89,21,("bde2ff",83),1.5)
    c.line([28,35,49,55,28,75],10,("000619",143))
    c.line([28,34,49,54,28,74],9,grad(24,35,44,73,(0,"f8ffff"),(1,"c7edff")))
    c.line([58,74,83,74],8,("062438",185))
    c.line([58,73,83,73],7.5,"64f5c8")

def paper(c):
    tile(c,"ffea9f","ffc62f","ed8121")
    c.round(16,21,80,76,10,("bc560f",91))
    c.round(16,19,80,75,10,"fff1ca")
    c.round(16,17,80,74,10,vert(16,91,(0,"ffffff"),(1,"fffdf3")))
    c.box(16,31,80,1.5,"fce7af")
    for x in range(28,92,14):
        c.disc(x,21,3.3,"b8712c")
        c.line([x,13,x,20],4.6,vert(13,22,(0,"e8f2fa"),(1,"697696")))
    for y in [44,57,70]:
        c.line([29,y,77 if y==44 else 61 if y==57 else 50,y],3.4,"a8bbdb")
    c.poly([52,83,59,66,90,35,101,46,69,78],("995118",82))
    c.poly([52,80,59,63,90,32,101,43,70,74],"fd9457")
    c.poly([59,63,86,36,93,43,66,70],"ffd251")
    c.poly([86,36,90,32,101,43,97,47],"fd625f")
    c.poly([52,80,59,63,70,74],"f9c59a")
    c.poly([52,80,55,72,60,77],"42355d")

def brush(c):
    tile(c,"ffb2ac","f86591","c22687")
    c.path("M 19 81 C 8 64 15 49 34 44 C 24 17 72 9 72 34 C 95 25 108 60 89 72 C 90 90 75 103 58 93 C 42 105 22 97 19 81",
           vert(19,96,(0,"fffcfc"),(1,"ffdee1")))
    for x,y,r,a,b in [(28,57,8,"e578ff","8649e5"),(45,35,8,"ff7772","e13764"),
                      (67,45,8,"ffce55","fd7e2b"),(82,67,8,"5cebc0","0ca9b3"),
                      (68,82,6,"7acaff","3c74ee")]:
        c.disc(x,y,r,radial(x-r*.45,y-r*.48,1.7*r,1.7*r,(0,a),(1,b)))
    c.path("M 28 87 Q 32 85 33 78 Q 37 66 46 70 L 52 75 Q 52 90 28 87","7d2b78")
    c.path("M 24 87 Q 31 84 31 77 Q 33 65 45 67 L 51 73 Q 49 89 24 87",
           vert(67,87,(0,"30277e"),(1,"5648bd")))
    c.path("M 41 68 Q 59 43 87 15 Q 97 7 95 19 Q 81 45 51 76 Z",
           grad(55,53,72,65,(0,"393765"),(.54,"211d50"),(1,"15153c")))
    c.poly([41,67,54,50,64,59,50,75],grad(44,57,59,69,(0,"c5d6ed"),(.48,"f7f7ff"),(1,"7c92bf")))
    c.path("M 62 47 Q 78 26 89 18","8885d1",2)

def calculator(c):
    tile(c,"ffcb76","ff9d40","f25d26")
    c.round(18,17,76,82,14,("953527",125))
    c.round(18,14,76,82,14,vert(14,96,(0,"394762"),(1,"172035")))
    c.round(26,22,60,17,5,vert(22,39,(0,"aacced"),(1,"e1f3ff")))
    for i in range(3):
        for j in range(3):
            if i==2 and j==2:continue
            x=26+i*21;y=46+j*15
            fill=vert(y,y+12,(0,"ffbe59"),(1,"ff8127")) if i==2 else vert(y,y+12,(0,"f0f6ff"),(1,"aec4dd"))
            c.round(x,y,17,27 if i==2 and j==1 else 12,4,fill)
    c.line([72,52,80,52],2,"ffffff")
    c.line([76,48,76,56],2,"ffffff")
    for y in [72,77]:
        c.line([72,y,80,y],2,"ffffff")

def planet(c):
    tile(c,"ab87ff","7146ee","3522ad")
    for x,y,r in [(27,20,1.2),(85,85,1.1),(15,58,1.3),(69,14,1.6),(36,94,1.7),(96,69,1.2)]:
        c.disc(x,y,r,"fffbf4")
    for x,y,s in [(87,24,6),(61,94,3),(19,48,3)]:
        c.poly([x-s,y,x-1,y-1,x,y-1.3*s,x+1,y-1,x+s,y,x+1,y+1,x,y+1.3*s,x-1,y+1],"fff5d9")
    ring=[]
    for i in range(193):
        t=2*pi*i/192
        u,v=49*cos(t),12*sin(t)
        ring.append((56+.88*u+.475*v,56-.475*u+.88*v))
    c.line(ring,6,"ffbbeb")
    c.disc(56,57,33.5,"512797")
    c.disc(56,55,33,radial(41,28,64,62,(0,"fff9b4"),(.35,"ffbc93"),(.65,"fa6bbb"),(1,"b32fc3")))
    c.path("M24 49 Q43 53 76 29 Q75 29 73 27 Q45 45 25 43",("fff4c0",80))
    c.path("M24 63 Q57 61 86 42 L88 47 Q69 67 29 75 Z",("b838c5",72))
    c.line(ring[:97],6,grad(13,78,100,42,(0,"c6fbff"),(.34,"ffffff"),(1,"ffe3f6")))
    c.disc(34,65,3,"fff5e3")

def gamepad(c):
    tile(c,"7af1e6","14c3b3","087c9b")
    c.disc(34,57,24,("095376",55))
    c.path("M 15 74 C 15 53 21 33 34 32 Q 42 31 50 35 L 63 35 C 81 26 92 35 97 60 C 106 102 86 95 72 77 L 42 77 C 24 97 12 94 15 74",
           ("09416a",114))
    c.path("M 14 69 C 16 49 21 29 34 29 Q 42 27 50 31 L 63 31 C 81 22 92 31 97 56 C 106 98 86 91 72 73 L 42 73 C 24 93 11 90 14 69",
           vert(28,85,(0,"ffffff"),(.58,"eaf8ff"),(1,"b1d3e4")))
    c.line([28,32,35,30,43,31],2,"ffffff")
    c.round(24,49,24,8,2.6,"264259")
    c.round(32,41,8,24,2.6,"264259")
    c.disc(36,53,3.6,"3d5263")
    for x,y,col in [(76,43,"ffa429"),(67,52,"3683ef"),(85,52,"ee526a"),(76,61,"19bb88")]:
        c.disc(x,y,4.5,col)
    for x in (52,60):c.line([x-1,65,x+1,65],3.2,"8ea9c3")

def gear(c):
    tile(c,"c5d6eb","8ea3bf","50617e")
    def contour(y,r,z):
        pts=[]
        for i in range(10):
            for t,d in [(-.5,r),(-.30,r+1),(-.215,z-1),(-.14,z),(.14,z),(.215,z-1),(.30,r+1)]:
                angle=(i+t)*pi/5
                pts.append((56+sin(angle)*d,y+cos(angle)*d))
        return pts
    c.poly(contour(59,30,40),"405578")
    c.poly(contour(56,30,40),grad(26,21,75,92,(0,"ffffff"),(.48,"e2edf7"),(1,"adc7e2")))
    c.disc(56,56,24,"8598b5")
    c.disc(56,57,23,vert(32,80,(0,"344969"),(1,"697d99")))
    c.disc(56,56,17,vert(40,76,(0,"a8c0de"),(1,"e2f1fd")))
    c.disc(56,56,11.3,vert(43,66,(0,"455a78"),(1,"798fa6")))

def document(c):
    c.path("M 21 100 L21 15 Q21 8 28 8 L67 8 L92 33 92 100 Q92 106 84 106 L28 106 Q21 106 21 100",
        vert(9,106,(0,"ffffff"),(.66,"eff5ff"),(1,"bdd7fb")))
    c.poly([67,8,92,33,92,57,67,33],("749ade",64))
    c.path("M 67 8 L67 27 Q67 33 73 33 L92 33",vert(8,33,(0,"cce1ff"),(1,"91b9f3")))
    for i in range(5):
        c.line([35,44+10*i,75 if i!=4 else 63,44+10*i],3.7,"7a9bc6")

def launcher(c):
    tile(c,"bbbdff","8267f2","4742cf")
    for j in range(2):
        for i in range(2):
            c.round(23+36*i,23+36*j,29,29,8,"ffffff")

def symbol(c):
    # Daybreak. Three folded ribbons and a rising sun.
    c.disc(96,35,17,vert(18,52,(0,"ffe58a"),(1,"ff9657")))
    c.path("M 9 100 L 48 29 Q 55 16 63 29 L 85 67 L 72 89 L 55 57 L 34 100 Q 31 107 24 107 L 13 107 Q 5 107 9 100",
           grad(39,32,75,99,(0,"ffd790"),(.34,"ff9173"),(1,"ef467c")))
    c.path("M 55 57 L 46 76 L 61 104 Q 64 109 70 106 L 79 96 Z",
           grad(51,62,68,106,(0,"bd3775"),(1,"744bd3")))
    c.path("M 60 104 L 86 61 Q 94 49 101 62 L 123 100 Q 127 107 119 107 L 107 107 Q 102 107 100 103 L 94 90 L 86 103 Q 84 107 78 107 L 65 107 Q 62 107 60 104",
           grad(94,54,78,111,(0,"8cf7fc"),(.45,"57caff"),(1,"6884ff")))

def pointer(c):
    d="M 4 4 L 5 45 L 16 34 L 24 51 L 33 46 L 24 30 L 40 29 Z"
    c.path(d,"ffffff",6)
    c.path(d,"101831")
    c.path("M 6 9 L 7 39 16 30 24 47 29 45 20 28 34 27",vert(8,46,(0,"314565"),(1,"121e35")))

TILES=[folder,console,paper,brush,calculator,planet,gamepad,gear,document,launcher]

def icons_raw():
    parts=[]
    for draw in TILES:
        c=Canvas(112,112,6)
        draw(c)
        parts.append(c.raw())
    return b"".join(parts)

def proof():
    icons=icons_raw()
    w,h=112*5,112*2+148
    result=bytearray(b"\x39\x1e\x15\xff"*w*h)
    def place(raw,x,y,n):
        for j in range(n):
            for i in range(n):
                start=(i+n*j)*4
                a=raw[start+3]
                dest=(x+i+w*(y+j))*4
                for k in range(3):
                    result[dest+k]=round((raw[start+k]*a+result[dest+k]*(255-a))/255)
    for i in range(10):
        place(icons[i*112**2*4:],(i%5)*112,(i//5)*112,112)
    c=Canvas(132,132,5);symbol(c)
    place(c.raw(),214,232,132)
    c=Canvas(56,56,4);pointer(c)
    place(c.raw(),390,270,56)
    png("build/icons.png",w,h,result)

def downsample(buf,n,step):
    """Area downsampling in premultiplied space for the small title icons."""
    out=bytearray()
    for y in range(0,n,step):
        for x in range(0,n,step):
            b=g=r=a=0
            for i in range(step):
                j=((y+i)*n+x)*4
                for _ in range(step):
                    w=buf[j+3];a+=w;b+=buf[j]*w;g+=buf[j+1]*w;r+=buf[j+2]*w;j+=4
            den=max(a,1)
            out.extend((round(b/den),round(g/den),round(r/den),round(a/step**2)))
    return bytes(out)

def small(icons,mark):
    stride=112*112*4
    return b"".join(downsample(icons[i:i+stride],112,4) for i in range(0,len(icons),stride))+downsample(mark,132,4)

def status_icons():
    # Every glyph occupies a 24-pixel square, including optical sidebearings.
    buf=bytearray()
    for icon in range(5):
        c=Canvas(24,24,12)
        if icon in (0,1):
            c.path("M 2 9 Q 2 8 3 8 L 6 8 10 4.5 Q 11 3.5 11 5 L11 19 Q11 20.5 10 19.5 L6 16 3 16 Q2 16 2 15 Z","fffaff")
            if icon==0:
                c.path("M 14 8 Q 17.6 12 14 16 M 17 5 Q 23 12 17 19","ffffff",1.95)
            else:
                c.path("M 15 9 L 21 15 M 21 9 L 15 15","ffffff",1.9)
        elif icon==2:
            for y,x in [(8,9),(16,15)]:
                c.line([3,y,x-2.5,y],1.9,"ffffff")
                c.line([x+2.5,y,21,y],1.9,"ffffff")
                c.line([(x+2.5*cos(i*pi/16),y+2.5*sin(i*pi/16)) for i in range(33)],1.85,"ffffff")
        elif icon==3:
            c.line([(10.5+6.65*cos(i*pi/24),10.5+6.65*sin(i*pi/24)) for i in range(49)],1.9,"ffffff")
            c.line([15.4,15.4,20.7,20.7],2.1,"ffffff")
        else:
            c.path("M 10 2 Q 11 11 19 12 Q 11 13 10 22 Q 9 13 1 12 Q 9 11 10 2","ffbd8c")
            c.path("M 19 1 Q 19.3 4.7 23 5 Q 19.3 5.3 19 9 Q 18.7 5.3 15 5 Q 18.7 4.7 19 1","ffe0a0")
        buf.extend(c.raw())
    return bytes(buf)
