"""Original indexed textures, lettering, low-poly models and Clover score."""
from math import sin, cos, hypot, atan2, tau, sqrt
import random
import struct


def words(*values):
    return struct.pack("<"+"H"*len(values), *(v & 65535 for v in values))


def rgb(r,g,b):
    return (int(r)>>3)*2048 + (int(g)>>2)*32 + (int(b)>>3)


def spectrum(t):
    return rgb(*(128+126*cos(t*tau-k) for k in (0,2,4)))


def aurora(i):
    # A periodic gradient with two dark troughs between the hot and cool peaks.
    t=i*tau/160
    level=.14+.86*(.5+.5*cos(3*t))**.7
    return rgb(*(min(255,level*(132+123*cos(t-k))+32*level**4) for k in (0,2,4)))


def palette():
    ramps = [(32,38,96),(0,224,255),(255,42,143),(255,162,38),
             (124,85,255),(82,255,185),(163,189,227),(250,247,255)]
    for r,g,b in ramps:
        for i in range(32):
            yield rgb(*(min(255, v*i/24+max(0,i-24)*22) for v in (r,g,b)))


def light(s,d):
    if 1 <= s <= 32:
        return 33+round(63*max(0,cos(tau*(s-1-d)/32)))
    if 33 <= s <= 96:
        return (d&224)+min(31,4+(d&31)*(s-33)//48)
    if 97 <= s <= 128:
        return (d&224)+((d&31)*(128-s)+5*(s-97))//31
    if 129 <= s <= 192:
        return 128+((d&31)*(192-s)+22*(s-129))//63
    if 193 <= s <= 224:
        return 64+min(31,(d&31)+s-193)
    return d


# Five columns per glyph. Bits run from cap height down to baseline.
letters = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./ ",
    """7e0909097e 7f49494936 3e41414122 7f4141221c 7f49494941 7f09090901
    3e4141497a 7f0808087f 41417f4141 2040413f01 7f08142241 7f40404040
    7f020c027f 7f0408107f 3e4141413e 7f09090906 3e4151215e 7f09192946
    2649494932 01017f0101 3f4040403f 1f2040201f 7f2018207f 6314081463
    0304780403 6151494543 3e5149453e 00427f4000 6251494946 2241494936
    1814127f10 2745454539 3e49494932 0171090503 3649494936 264949493e
    0808080808 0060600000 6010080403 0000000000""".split()))


def art():
    buf = bytearray(65536)
    tags = []
    cursor = 0
    def label(name,text,scale,ink,slant=0):
        nonlocal cursor
        w,h = (len(text)*6-1)*scale+slant,7*scale
        tags.append(f"{name}:\n.word 7,10,0,65535,{w},{h},320,{cursor},3,{w}")
        for y in range(h):
            for x in range(w):
                q = (x-slant*(h-1-y)//h)//scale
                if 0<=q<len(text)*6 and q%6<5 and bytes.fromhex(letters[text[q//6]])[q%6] & (1<<(y//scale)):
                    buf[cursor] = ink
                cursor += 1
    label("logo","PRISM",12,255,24)
    label("subtitle","BEYOND THE HORIZON",3,251)
    for i,t in enumerate(("SPECTRUM","VECTORS","SOLID STATE","ORBITAL","HORIZON","LIGHT LAB","ELEMENTAL","COLOR")):
        label(f"tag{i}",f"0{i} / {t}",1,251)
    label("credit","FURIO SYSTEMS  /  FM-16",2,56)
    label("sign","GEMINI-16  /  PRISM  /  CLOVER",2,251)
    label("again","THE JOURNEY CONTINUES",2,90)
    assert cursor <= 56000, cursor
    # A cutaway gas giant, transparent outside its limb.
    for y in range(64):
        for x in range(64):
            a,b=x-31.5,y-31.5
            r=hypot(a,b)
            if r<30:
                z=sqrt(900-r*r)
                stripe=sin(.68*b+.05*z+sin(a/9))+0.35*sin(b*2)
                buf[56000+y*64+x]=(96 if stripe>0 else 64)+int(5+20*max(0,(z-a-b)/52))
    # 8x8 wrapping map of 8x8 circuit tiles. Tile zero's origin keys out the sky.
    for i in range(64):
        buf[60100+i*4:60104+i*4]=words(1+(i+i//8)%2,0)
    for i in range(128):
        x,y=i%8,i//8%8
        buf[60400+64+i]= (55 if i<64 else 88) if x==0 or y==0 else (137 if i<64 else 14)
    buf[60464]=0
    buf[60600:60616]=words(3,0,0,60100,3,60400,3,0x0808)
    return buf,"\n".join(tags)


def fields():
    rng=random.Random(192)
    dust=bytearray(64000)
    for _ in range(370):
        p=rng.randrange(321,63679)
        dust[p]=rng.choice([16,20,25,43,53,248])
        if dust[p]==248:
            for j in (-320,320,-1,1):
                dust[p+j]=21
    lab=bytearray(65536)
    waves=bytearray()
    for y in range(256):
        for x in range(256):
            waves.append(round(144+43*sin(hypot(x-110,y-150)*.105)+35*cos((x+y)*.07)))
            if x<160 and y<100:
                i=y*160+x
                a,b=x-80,y-50
                r=hypot(a,b)
                theta=atan2(b,a)
                lab[i]=1+round(32*(theta/tau+.17*sin(r*.27+3*theta)))%32
                lab[16000+i]=(32 if int(r/9+theta*4/tau)%2 else 128)+24
                lab[32000+i]=97+int(26*abs(a)/80) if r>41 else 0
                lab[48000+i]=193+int(30*(1-r/21)) if r<21 else 0
    return dust,lab,waves


def mesh(name,points,faces):
    assert len(points)<=64 and len(faces)<=128
    data=[len(points),len(faces)]
    for p in points:
        assert sum(v*v for v in p)<=100**2
        data.extend(p)
    for i,j,k,material in faces:
        assert min(i,j,k)>=0 and max(i,j,k)<len(points)
        a,b,c=points[i],points[j],points[k]
        u,v=[[p-q for p,q in zip(t,a)] for t in (b,c)]
        n=[u[t-2]*v[t-1]-u[t-1]*v[t-2] for t in range(3)]
        length=sqrt(sum(x*x for x in n))
        data.extend([128+6*t for t in (i,j,k)])
        data.extend(round(48*x/length) for x in n)
        data.append(32*material+4)
    return name+":\n.word "+",".join(map(str,data))


def models():
    for name,n,r,h in (("diamond",5,57,64),("satellite",4,20,24),("spire",8,38,80)):
        pts=[(round(r*cos(i*tau/n)),0,round(r*sin(i*tau/n))) for i in range(n)]
        pts.extend([(0,h,0),(0,-h,0)])
        faces=[]
        for i in range(n):
            j=(i+1)%n
            faces.extend([(i,n,j,1+i%2),(i,j,n+1,4+i%2)])
        yield mesh(name,pts,faces)
    for name,n,r,h in (("box",4,61,43),):
        pts=[(round(r*cos(i*tau/n)),y,round(r*sin(i*tau/n))) for y in (-h,h) for i in range(n)]
        faces=[]
        for i in range(n):
            j=(i+1)%n
            faces.extend([(i,i+n,j,1+i%3),(j,i+n,j+n,6)])
        for i in range(1,n-1):
            faces.extend([(0,i,i+1,4),(n,n+i+1,n+i,5)])
        yield mesh(name,pts,faces)
    # Octagonal orbital ring. Each spoke has a triangular cross section.
    pts=[]
    faces=[]
    for i in range(10):
        for radius,y in ((66,-11),(66,11),(39,0)):
            pts.append((round(radius*cos(tau*i/10)),y,round(radius*sin(tau*i/10))))
        for j in range(3):
            a,b=i*3+j,i*3+(j+1)%3
            c,d=(a+3)%30,(b+3)%30
            faces.extend([(a,b,c,(1,6,4)[j]),(c,b,d,(6,2,5)[j])])
    yield mesh("halo",pts,faces)
    yield mesh("delta",[(0,0,78),(-76,-8,-44),(0,0,-22),(76,-8,-44),(0,24,-32),(0,-17,-28)],
               [(0,4,1,6),(1,4,2,2),(2,4,3,2),(3,4,0,1),
                (0,1,5,4),(1,2,5,3),(2,3,5,3),(3,0,5,6)])


def score():
    data=bytearray(words(0,0,7,65535))
    def event(dt,voice,op,value=0):
        data.extend(words(dt,0,op+256*voice,value))
    for bar,root in enumerate((38,34,41,36,38,34,43,36)):
        for step in range(16):
            def pitch(n):
                return round(7040*2**((root+n-69)/12))
            if step%4==0:
                event(0,0,1,pitch(0))
                event(0,2,1,pitch((24,31,27,34,36,31,29,26)[(bar+step//4)%8]))
            event(0,1,1,pitch((12,19,26,27,31,19,24,26)[step%8]))
            if step%2==0:
                event(0,3,1,1200)
            event(740,3,2)
            event(1300,1,2)
            event(716,0,2 if step%4==2 else 3,pitch(0))
    data.extend(words(0,0,8,0)+words(0,0,0,0))
    return data
