"""Generate the original Snowrest illustration and app icons from geometry.
Only needed to regenerate the checked-in assets. Dependencies: Pillow, NumPy.
"""
from pathlib import Path
from math import sin, cos, pi
import random, struct, io
from PIL import Image, ImageDraw
import numpy as np

OUT = Path(__file__).resolve().parents[1] / "assets"
OUT.mkdir(exist_ok=True)
rng = random.Random(512)
S = 5
W, H = 516, 194

def gradient(stops):
    grid = np.arange(H*S)/S
    return np.stack([np.interp(grid,[t[0] for t in stops],[int(t[1][i:i+2],16)
                   for t in stops]) for i in (0,2,4)],1)[:,None,:] + np.zeros((1,W*S,1))

def glow(img, x, y, w, h, col):
    yy,xx = np.ogrid[:img.shape[0],:img.shape[1]]
    q = ((xx/S-x)/w)**2+((yy/S-y)/h)**2
    img += np.exp(-q[:,:,None]) * col

def rgbim(a):
    return Image.fromarray(np.clip(a,0,255).astype(np.uint8))

sky = gradient([(0,'122442'),(42,'24446d'),(83,'4873a0'),(124,'749fc0'),(194,'cbdef7')])
glow(sky,370,102,140,50,(56,28,15))
glow(sky,338,50,53,53,(14,20,24))
glow(sky,338,50,25,25,(20,23,21))
im = rgbim(sky)
d = ImageDraw.Draw(im,'RGBA')
def pts(p): return [(round(x*S),round(y*S)) for x,y in p]
def poly(p,c):d.polygon(pts(p),fill=c)
def line(p,c,w=1):d.line(pts(p),fill=c,width=max(1,round(S*w)),joint='curve')
def circ(x,y,r,c):d.ellipse([round((x-r)*S),round((y-r)*S),round((x+r)*S),round((y+r)*S)],fill=c)
def rect(x,y,w,h,c):d.rectangle([round(x*S),round(y*S),round((x+w)*S),round((y+h)*S)],fill=c)
def curve(x0,x1,fun,step=2):return [(x, fun(x)) for x in range(x0,x1+1,step)]
def hill(points,c):poly(points+[(points[-1][0],220),(points[0][0],220)],c)
def star(x,y,r,c):
    poly([(x+cos(i*pi/4)*r*(1 if i%2==0 else .24),y+sin(i*pi/4)*r*(1 if i%2==0 else .24)) for i in range(8)],c)
def fir(x,y,h,c,snow=None):
    w=h*rng.uniform(.145,.223)
    line([(x,y),(x,y-h*.84)],c,h*.034)
    for i in range(6):
        b=y-h*(.11+.135*i)
        span=w*(1-i*.123)
        peak=min(y-h,b-.27*h) if i==5 else b-h*(.33-.019*i)
        for side in (-1,1):
            ax=x+side*span*rng.uniform(.86,1.13)
            p=[(x,peak),(x+(ax-x)*.51,b-.09*h),(ax,b),(x+(ax-x)*.76,b-.01*h),
               (ax+side*.02*h,b+.03*h),(x+(ax-x)*.36,b+.015*h),(x,b-.045*h)]
            poly(p,c)
            if snow and (side==-1 or rng.random()<.69):
                line(p[:3],snow,h*.016)
                for j in range(4):
                    a=rng.uniform(.4,1)
                    circ(x+(ax-x)*a,b-(1-a)*h*.17,h*.015*rng.uniform(.5,1.5),snow)

for _ in range(185):
    x=rng.uniform(0,W);y=rng.uniform(0,103)
    circ(x,y,rng.uniform(.2,.73),(232,248,255,rng.randint(65,210)))
for x,y,r in [(153,32,1.8),(289,16,1.4),(247,71,2.3),(452,49,1.9),(175,83,1.5),(49,85,2)]:
    star(x,y,r,'#e4f3ff')
circ(338,50,15.6,'#ffefd1')
circ(334,57,2.3,(243,212,177,98));circ(344,45,1.6,(247,218,186,105))
for i in range(12):
    x=rng.uniform(174,452); y=rng.uniform(62,98); w=rng.uniform(22,97)
    poly([(x,y),(x+w*.47,y-1.3),(x+w,y+.3),(x+w*.4,y+.7)],(237,214,213,rng.randint(8,48)))
# Snow-lit distant mountains.
for x, y, w in [(187,86,90),(281,73,77),(443,80,87),(392,88,67),(92,80,79),(35,85,83),(232,89,80)]:
    L=[(x-w,131),(x-w*.69,y+(131-y)*.61),(x-w*.55,y+(131-y)*.59),
       (x-w*.32,y+(131-y)*.25),(x-w*.24,y+(131-y)*.29),(x,y)]
    R=[(x+w*.16,y+(131-y)*.19),(x+w*.23,y+(131-y)*.17),
       (x+w*.46,y+(131-y)*.46),(x+w*.58,y+(131-y)*.49),(x+w,131)]
    poly(L+R,'#3f6291')
    poly([(x,y)]+R+[(x-5,131),(x+5,y+19),(x+1,y+14),(x+6,y+9)],'#314f7e')
    poly(L[2:]+R[:3]+[(x+w*.19,y+(131-y)*.29),(x+w*.21,y+(131-y)*.36),
       (x+w*.055,y+6),(x+w*.065,y+11),(x,y+5),(x-w*.077,y+14),
       (x-w*.061,y+9),(x-w*.19,y+20),(x-w*.155,y+12),(x-w*.31,y+18)],'#8aa9d0')
    poly([(x,y),(x-w*.19,y+14),(x-w*.24,y+(131-y)*.29)],'#d6d9ed')
hill(curve(0,W,lambda x:105+5*cos(.035*x)+6*sin(.014*x)),'#365985')
for x in np.arange(0,W,2):
    y=112+6*cos(.035*x)+6*sin(.014*x)
    fir(x,y, rng.uniform(8,19),'#365985')
hill(curve(0,W,lambda x:120+6*sin(x*.027)),'#22456d')
for x in range(0,W,3):fir(x,128+sin(x*.027)*5,rng.uniform(13,27),'#22456d')
hill(curve(0,W,lambda x:134+7*cos(x*.02)-.048*(x-265)),'#8fb0d5')
hill(curve(0,W,lambda x:141+5*sin(x*.028)-.06*(x-265)),'#bed8ed')
for x in range(-10,300,6):fir(x,147+8*sin(x*.046),rng.uniform(15,46),'#163555','#476894')
for x in range(415,532,7):fir(x,136+3*sin(x),rng.uniform(23,48),'#1c395e','#4a6f98')
for x,y,h in [(310,133,37),(320,140,52),(291,140,30),(443,135,48),(458,134,52),(468,143,64)]:
    fir(x,y,h,'#153053','#5981ad')
# Lantern-lit hut, split roof, brick chimney and a wisp of smoke.
for j in range(29):
    circ(402+sin(j*.22)*3+j*.31,94-j*.94,1.6+j*.15,(205,225,236,28-j//2))
rect(398,92,8,24,'#493746');rect(397,91,10,2.8,'#9c786b'); rect(396,90.5,11,1.5,'#fff6f1')
poly([(343,113),(362,94),(383,117),(383,141),(343,142)],'#673f39')
poly([(383,113),(426,114),(426,136),(383,141)],'#442d30')
for j in range(8):
    line([(344,119+3*j),(383,119+3*j),(426,116+3*j)],(243,151,90,58),.7)
for x,y in [(348,122),(369,122),(392,120),(408,119)]:
    rect(x-2,y-1,12,14,'#40242a');rect(x,y,8,11,'#ffc067')
    rect(x+1,y+1,6,8,'#fff3b4')
    line([(x+3.8,y),(x+3.8,y+11)],'#b46937',.94)
    line([(x,y+5),(x+8,y+5)],'#b46937',.94)
    line([(x-1,y+11),(x+9,y+11)],'#f7be7a',1.45)
rect(358,123,8,19,'#392630');rect(359.5,124,5,8,'#ffcf75')
circ(362,110,4,'#f8bb64');circ(362,110,3.2,'#fffab8')
line([(362,106),(362,114)],'#784336',.8);line([(358,110),(366,110)],'#784336',.8)
poly([(361,92),(409,95),(433,116),(383,119)],'#26304a')
poly([(361,89),(409,91),(434,113),(384,116)],'#98b5d5')
poly([(361,89),(409,91),(434,113),(396,108)],'#e2e9f1')
line([(334,120),(361,92),(385,118),(431,115)],'#342c37',4.5)
line([(333,117),(361,88),(385,114),(432,111)],'#f5f5f6',4)
for i in range(6):
    x=386+i*8
    line([(x,115-i*.47),(x,119-i*.5+rng.random()*2)],'#d9e9f7',1)
hill(curve(0,W,lambda x:144+.00035*(x-324)**2+4*cos(x*.042)),'#afcce9')
for x,y in [(342,135),(418,135),(434,134),(333,138)]:
    for i in range(5):circ(x+i*1.8,y+4+rng.uniform(-1,2),4,'#456488')
a=np.array(im,dtype=float)
for x,y in [(352,126),(373,126),(397,124),(412,123),(362,110)]:
    glow(a,x,y,10,12,(96,44,9))
glow(a,362,144,31,7,(48,7,-32))
glow(a,402,141,27,6,(50,9,-22))
im=rgbim(a);d=ImageDraw.Draw(im,'RGBA')
# A sinuous illuminated footpath leading into the foreground.
poly([(358,141),(368,141),(354,146),(383,152),(378,159),(352,165),
       (325,193),(244,193),(296,172),(365,155),(341,148)],(255,229,195,165))
for i in range(18):
    y=143+i*1.48
    x=357+sin((i-5)*.44)*11-(i%2)*4
    line([(x,y),(x+1.2+i*.053,y+.22)],'#94abca',.78)
hill(curve(0,W,lambda x:162+9*cos(x*.018)+7*sin(x*.036)),'#7398c3')
for x,y,h in [(470,161,58),(495,158,92),(512,165,116),(445,165,31),
                (272,168,45),(261,165,34),(235,187,26),(290,177,32)]:
    fir(x,y,h,'#112a48','#7693b8')
hill(curve(0,W,lambda x:179+4*cos(x*.026)+6*sin(x*.04)),'#456a98')
for x,y,h in [(479,189,53),(498,201,76),(518,194,47),(303,194,42),(315,195,26)]:
    fir(x,y,h,'#102741','#52739b')
# A calm pocket of dark foreground gives the controls legible contrast.
a=np.array(im,dtype=float)
yy,xx=np.ogrid[:H*S,:W*S]
m=np.clip((1-(xx/S-130)/204)*.67,0,.85)*np.clip((yy/S-50)/62,0,1)
a=a*(1-m[:,:,None])+np.array([12,37,67])*m[:,:,None]
a+=np.random.default_rng(237).normal(0,1.55,(H*S,W*S,1))
im=rgbim(a)
im.resize((W*2,H*2),Image.Resampling.LANCZOS).save(OUT/'winter.png',optimize=True)

def logo(n):
    global S,im,d
    S=n/100
    y,x=np.ogrid[:n,:n]
    v=(((x+y*.7)/n/1.7)[:,:,None])
    a=(1-v)*[64,153,235]+v*[23,50,125]
    glow(a,26,4,50,40,(18,25,19))
    im=rgbim(a).convert('RGBA')
    mask=Image.new('L',(n,n),0)
    ImageDraw.Draw(mask).rounded_rectangle((0,0,n-1,n-1),radius=n*.238,fill=255)
    im.putalpha(mask)
    d=ImageDraw.Draw(im,'RGBA')
    for i in range(6):
        a=i*pi/3
        def p(r,l=0):return 50+sin(a)*r+l*cos(a),50+cos(a)*r-l*sin(a)
        line([p(0),p(34)],'#ffffff',5.5)
        circ(*p(34),2.7,'#ffffff')
        for k in [-1,1]:
            line([p(17),p(26,k*9)],'#ffffff',4.3)
            circ(*p(26,k*9),2.15,'#ffffff')
    star(79,21,7,'#ffe4a1')
    return im
logo(1024)
im.save(OUT/'snowrest.ico',sizes=[(n,n) for n in (16,24,32,48,64,128,256)])
im.save(OUT/'snowrest.icns')
