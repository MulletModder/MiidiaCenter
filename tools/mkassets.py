# fonts, icons and the baked room -> romfs. usage: mkassets.py BAKE_DIR FONT_DIR ROMFS_DIR [DAY_BAKE_DIR]
import sys,struct,zlib,os
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
bake,fd,out=sys.argv[1:4]
os.makedirs(out,exist_ok=True)
CP=[*range(32,127),*range(0xa1,0x180),*range(0x386,0x3cf),*range(0x401,0x460),0x2010,0x2011,0x2012,0x2013,0x2014,0x2015,0x2018,0x2019,0x201a,0x201c,0x201d,0x201e,0x2020,0x2022,0x2026,0x2032,0x2033,0x2039,0x203a,0x20ac,0x2116,0x2122,0x2190,0x2191,0x2192,0x2193,0x2212,0x25cf,0x2605,0xfffd]
def font(name,file,size,axes,W=512):
    f=ImageFont.truetype(f'{fd}/{file}',size); f.set_variation_by_axes(axes); asc,desc=f.getmetrics()
    from PIL import features
    miss=f.getmask('\uffff').getbbox(), bytes(f.getmask('\uffff'))
    x=y=1; rh=0; H=1024; im=Image.new('L',(W,H)); G=[]
    for c in CP:
        ch=chr(c)
        if c>0x7e and (f.getmask(ch).getbbox(),bytes(f.getmask(ch)))==miss: continue
        b=f.getbbox(ch,anchor='ls'); w,h=b[2]-b[0],b[3]-b[1]; adv=f.getlength(ch)+(1 if c==32 and size<=12 else 0)
        if x+w+1>W: x=1;y+=rh+1;rh=0
        if w and h: ImageDraw.Draw(im).text((x-b[0],y-b[1]),ch,font=f,fill=255,anchor='ls')
        G.append((c,x,y,w,h,b[0],b[1],round(adv*16))); x+=w+1; rh=max(rh,h)
    H=1
    while H<y+rh+1: H*=2
    im=im.crop((0,0,W,H)); d=struct.pack('<4sHHHhhH',b'FNT1',W,H,len(G),asc,desc,size)
    for g in G: d+=struct.pack('<HHHBBbbH',*[max(-128,min(127,v)) if i in(5,6) else v for i,v in enumerate(g)])
    d+=im.tobytes(); open(f'{out}/{name}.fnt','wb').write(struct.pack('<I',len(d))+zlib.compress(d,9)); print(name,W,H,len(G))
font('ui12','Rubik.ttf',12,[430]); font('ui16','Rubik.ttf',16,[600]); font('ui28','Rubik.ttf',28,[700])
font('rd13','Literata.ttf',13,[8,430]); font('rd16','Literata.ttf',16,[10,420]); font('rd20','Literata.ttf',20,[12,420]); font('rdh','Literata.ttf',21,[20,700])
# icons 24x24 cells on a 256x128 A8 sheet, drawn 8x
S=8; ic=Image.new('L',(256*S,128*S)); D=ImageDraw.Draw(ic)
def cell(i):
    ox,oy=(i%10)*25*S+4,(i//10)*25*S+4
    return lambda *p:[ (ox+x*S,oy+y*S) for x,y in p]
def P(c,*p,f=255): D.polygon(c(*p),fill=f)
def Rr(c,a,b,r,f=255,o=None,w=2): D.rounded_rectangle([*c(a)[0],*c(b)[0]],r*S,fill=f,outline=o,width=int(w*S))
def C(c,x,y,r,f=255,o=None,w=2): D.ellipse([*c((x-r,y-r))[0],*c((x+r,y+r))[0]],fill=f,outline=o,width=int(w*S))
c=cell(0); Rr(c,(2,4),(7,19),1); Rr(c,(8.5,2),(13,19),1); P(c,(14.5,5),(18.5,4),(22,18.5),(18,19.5)); Rr(c,(1,20.5),(23,22.5),.5)     # shelf
c=cell(1); P(c,(1,5),(6,4),(11,6),(11,21),(6,19),(1,20)); P(c,(23,5),(18,4),(13,6),(13,21),(18,19),(23,20))                               # read
c=cell(2); Rr(c,(1.5,3),(22.5,17),2,None,255,2); P(c,(9.5,6.5),(9.5,13.5),(15.5,10)); Rr(c,(7,19),(17,21),1)                             # tv
c=cell(3); Rr(c,(8,3),(10,18),0); Rr(c,(18.5,2),(20.5,16),0); P(c,(8,3),(20.5,1.5),(20.5,6),(8,7.5)); C(c,6.4,18.2,3.6); C(c,17,16.4,3.6) # music
c=cell(4); Rr(c,(1,6),(23,19),6); Rr(c,(4.5,11.3),(11.5,13.7),0,0); Rr(c,(6.8,9),(9.2,16),0,0); C(c,16,14.5,1.7,0); C(c,19.3,10.7,1.7,0)  # play
c=cell(5); [Rr(c,(3+i*4.3,3),(5+i*4.3,21),1) for i in range(4)]; P(c,(1,17),(2.2,19),(21.5,7),(20.3,5))                                   # count
c=cell(6); P(c,(5,2),(5,22),(21,12)); c=cell(7); Rr(c,(4,3),(10,21),1); Rr(c,(14,3),(20,21),1)                                          # play pause
c=cell(8); P(c,(2,12),(12,4),(12,20)); P(c,(12,12),(22,4),(22,20)); c=cell(9); P(c,(22,12),(12,4),(12,20)); P(c,(12,12),(2,4),(2,20))     # rew ff
c=cell(10); Rr(c,(3,4),(6,20),1); P(c,(7,12),(20,4),(20,20)); c=cell(11); Rr(c,(18,4),(21,20),1); P(c,(17,12),(4,4),(4,20))              # prev next
c=cell(12); P(c,(4,12),(9.5,17.5),(20.5,5.5),(22.5,7.5),(9.5,21.5),(2,14)); c=cell(13); Rr(c,(10.3,3),(13.7,21),1); Rr(c,(3,10.3),(21,13.7),1) # tick plus
c=cell(14); Rr(c,(3,10.3),(21,13.7),1); c=cell(15); D.arc([*c((3,3))[0],*c((21,21))[0]],40,330,fill=255,width=3*S); P(c,(15.5,8),(23,9.5),(21.5,2)) # minus loop
c=cell(16); C(c,12,12,11); c=cell(17); C(c,12,12,11); C(c,12,12,3.4,0)                                                                    # dot, disc
c=cell(18); Rr(c,(10.6,8),(13.4,17),0); P(c,(12,2),(5,9.5),(19,9.5)); Rr(c,(2,16),(4.5,22),0); Rr(c,(19.5,16),(22,22),0); Rr(c,(2,19.5),(22,22),0) # upload
c=cell(19); P(c,(1,1),(9,1),(9,4),(4,4),(4,9),(1,9)); P(c,(23,23),(15,23),(15,20),(20,20),(20,15),(23,15))                                 # full screen
import math
c=cell(20); P(c,*[(12+math.cos(math.radians(a+d))*q,12+math.sin(math.radians(a+d))*q) for a in range(0,360,45) for d,q in((-15,8),(-10,11.4),(10,11.4),(15,8))]); C(c,12,12,8.6); C(c,12,12,3.6,0)   # gear
c=cell(21); Rr(c,(1,4),(23,20),3); [D.arc([*c((x,8.4))[0],*c((x+7.2,15.6))[0]],50,310,fill=0,width=int(2.2*S)) for x in(4,12.8)]   # cc
c=cell(22); Rr(c,(2,8),(22,21),2.5); Rr(c,(5,10.8),(15,18.2),1,0); C(c,18.6,12.3,1.3,0); C(c,18.6,16.6,1.3,0); P(c,(11.2,8.5),(6,2.2),(7.6,1),(12.4,7),(17,1),(18.6,2.2),(13.4,8.5))   # channel
c=cell(23); Rr(c,(2,3),(22,21),1.5); [Rr(c,(x,y),(x+2.4,y+2.6),.4,0) for x in(3.6,18) for y in(4.6,8.8,13,17.2)]; Rr(c,(7.6,5),(16.4,11),.5,0); Rr(c,(7.6,13),(16.4,19),.5,0)   # film
c=cell(24); Rr(c,(1,2),(10,11),1); Rr(c,(12,2),(23,11),1); Rr(c,(1,13),(23,22),1); Rr(c,(3.4,15.2),(20.6,19.8),.5,0)   # panels
c=cell(25); Rr(c,(3,4.5),(21,7),.5); Rr(c,(9,2),(15,5),.8); P(c,(4.5,8.5),(19.5,8.5),(18.2,22),(5.8,22)); [Rr(c,(x,11),(x+1.4,19.5),.3,0) for x in(8.4,11.3,14.2)]   # trash
c=cell(26); P(c,(12,4),(2.5,14),(5,16.4),(12,9.2),(19,16.4),(21.5,14))   # up
c=cell(27); P(c,(16.5,2.5),(21.5,7.5),(8,21),(2,22),(3,16))   # pen
c=cell(28); [Rr(c,(3,y),(21,y+2.8),1) for y in(4.8,10.6,16.4)]   # menu
c=cell(29); P(c,(14,3),(5,12),(14,21),(16.4,18.6),(9.8,12),(16.4,5.4))   # back
c=cell(30)
for a,b in(((1,6),(1,18)),((1,18),(1,6))): P(c,(1,a[1]-1.5),(5.5,a[1]-1.5),(16,b[1]-1.5),(18,b[1]-1.5),(18,b[1]+1.5),(14.6,b[1]+1.5),(4.2,a[1]+1.5),(1,a[1]+1.5)); P(c,(17.5,b[1]-4.5),(23.5,b[1]),(17.5,b[1]+4.5))   # shuffle
ic=ic.resize((256,128),Image.LANCZOS); d=ic.tobytes(); open(f'{out}/icons.a8','wb').write(struct.pack('<I',len(d))+zlib.compress(d,9))
# room textures: exposure, soft shoulder, sRGB, ordered dither to RGB565
bay=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16-.47
G=['shell','a','b'] if not os.path.exists(f'{bake}/walls.npy') else ['shell','walls','a','b']
day=sys.argv[4] if len(sys.argv)>4 else None   # second bake, lit by daylight
for src,g,o in [(bake,g,g) for g in G]+([(day,g,g+'_d') for g in G] if day else []):
    a=np.load(f'{src}/{g}.npy').astype(np.float32)*1.7; a=np.where(a>.7,.7+.3*(1-np.exp(-(a-.7)/.3)),a)
    s=np.where(a<=.0031308,a*12.92,1.055*np.power(np.maximum(a,1e-6),1/2.4)-.055).clip(0,1)
    Image.fromarray((s*255).astype('u1')).save(f'{src}/{g}.png')
    n=a.shape[0]; b=np.tile(bay,(n//4,n//4))
    q=lambda ch,m:np.clip(np.floor(s[...,ch]*m+.5+b),0,m).astype('<u2')
    v=(q(0,31)<<11)|(q(1,63)<<5)|q(2,31); d=v.astype('<u2').tobytes()
    open(f'{out}/{o}.tex','wb').write(struct.pack('<I',len(d))+zlib.compress(d,9))
r=open(f'{bake}/room.bin','rb').read(); open(f'{out}/room.bin','wb').write(struct.pack('<I',len(r))+zlib.compress(r,9))
print({f:os.path.getsize(f'{out}/{f}') for f in sorted(os.listdir(out)) if os.path.isfile(f'{out}/{f}')})
