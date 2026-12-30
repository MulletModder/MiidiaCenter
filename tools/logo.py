# The person's picture -> clean TV (transparent) and the lettering alone. usage: logo.py PICTURE OUT_DIR
import sys,cv2,numpy as np
from scipy import ndimage as nd
src,out=sys.argv[1:3]; im=cv2.imread(src)[:,:,:3]; K=im.shape[1]/2576
s=lambda *v:[int(round(x*K)) for x in v]
b,g,r=[im[...,i].astype(int) for i in range(3)]; sat=im.max(2).astype(int)-im.min(2)
# editor toolbar: lay other static over it
x0,y0,x1,y1=s(996,800,1362,846); yy=s(880)[0]; n_=14; fe=np.pad(np.ones((y1-y0,x1-x0)),n_,mode='linear_ramp')[...,None]; A=np.s_[y0-n_:y1+n_,x0-n_:x1+n_]; B=im[yy:yy+y1-y0+2*n_,x0-n_:x1+n_].copy(); im[A]=(im[A]*(1-fe)+B*fe).astype('u1')
# selection frame: thin blue lines and small handles
X0,Y0,X1,Y1=s(836,562,1521,778); m=((abs(b-240)<9)&(abs(g-142)<9)&(abs(r-85)<9)).astype('u1')
for x in(X0,(X0+X1)//2,X1):
    for y in(Y0,(Y0+Y1)//2,Y1):
        if (x,y)!=((X0+X1)//2,(Y0+Y1)//2): m[y-6:y+6,x-6:x+6]=1
im=cv2.inpaint(im,m,3,cv2.INPAINT_TELEA)
# lettering: teal outline, then what it encloses unless that is static
b,g,r=[im[...,i].astype(int) for i in range(3)]
box=np.zeros(m.shape,bool); a,c,d,e=s(815,295,1580,800); box[c:e,a:d]=True
line=((b-r)>16)&(im.mean(2)<175)&box; line=nd.binary_closing(line,iterations=2)
lab,n=nd.label(~line); let=line.copy(); gr=im.mean(2); hp=np.abs(gr-cv2.GaussianBlur(gr.astype('f4'),(0,0),4))
for i in range(1,n+1):
    q=lab==i; k=q.sum()
    if k>200000 or q[0,0]: continue
    core=nd.binary_erosion(q,iterations=3)
    rough=np.median(hp[core]) if core.sum()>20 else 9
    if rough<4 and k>60 or 1500<k<2500 and gr[q].mean()>222: let|=q
let=nd.binary_opening(let,iterations=2); lab,n=nd.label(let); sz=nd.sum(let,lab,range(1,n+1)); let=np.isin(lab,[i+1 for i,v in enumerate(sz) if v>1500])
al=cv2.GaussianBlur(let.astype('f4'),(0,0),1.2)
ys,xs=np.where(let); p=8; q=np.s_[ys.min()-p:ys.max()+p,xs.min()-p:xs.max()+p]
cv2.imwrite(f'{out}/logo.png',np.dstack([im[q],(al[q]*255).astype('u1')]))
# TV
h,w=im.shape[:2]; f=4; sm=cv2.resize(im,(w//f,h//f),interpolation=cv2.INTER_AREA); gm=np.full(sm.shape[:2],cv2.GC_BGD,'u1')
P=lambda pts:np.array([[x*K/f,y*K/f] for x,y in pts],np.int32)
cv2.fillPoly(gm,[P([(490,60),(2160,70),(2165,1150),(490,1150)])],cv2.GC_PR_FGD); cv2.fillPoly(gm,[P([(545,120),(2110,130),(2115,1090),(545,1090)])],cv2.GC_FGD)
bg=np.zeros((1,65));fg=np.zeros((1,65)); cv2.grabCut(sm,gm,None,bg,fg,6,cv2.GC_INIT_WITH_MASK)
t=((gm&1)>0).astype('u1'); t=cv2.morphologyEx(t,cv2.MORPH_OPEN,np.ones((9,9),'u1')); t=nd.binary_fill_holes(t); 
t=cv2.GaussianBlur(cv2.resize(t.astype('f4'),(w,h),interpolation=cv2.INTER_CUBIC),(0,0),4); t=np.clip((t-.62)*4,0,1)
ys,xs=np.where(t>.5); q=np.s_[ys.min()-3:ys.max()+3,xs.min()-3:xs.max()+3]; cv2.imwrite(f'{out}/tv.png',np.dstack([im[q],(t[q]*255).astype('u1')]))
print(im[q].shape)
# what the app uses: banner 256x128, icon 48x48, and the lettering for the room's TV and the start screen (390x256 in 512x256 RGBA4444)
import struct,zlib
from PIL import Image,ImageFilter
cia,rom=sys.argv[3:5]; tv=Image.open(f'{out}/tv.png'); lo=Image.open(f'{out}/logo.png')
def fit(i,w,h): k=min(w/i.width,h/i.height); return i.convert('RGBa').resize((round(i.width*k),round(i.height*k)),Image.LANCZOS).convert('RGBA')
b=Image.new('RGBA',(256,128)); t=fit(tv,252,124); b.paste(t,((256-t.width)//2,2)); b.save(f'{cia}/banner.png')
org=Image.fromarray(cv2.imread(src)[:,:,2::-1]); x,y,u,v=s(30,560,480,1010); ic=org.crop((x,y,u,v)).resize((192,192),Image.LANCZOS)
t=fit(lo,180,180); pad=Image.new('L',(192,192)); pad.paste(t.getchannel('A'),((192-t.width)//2,(192-t.height)//2)); sh=pad.filter(ImageFilter.MaxFilter(11)).filter(ImageFilter.GaussianBlur(1.5))
ic.paste(Image.new('RGB',ic.size,(24,66,74)),(0,0),sh); ic.paste(t,((192-t.width)//2,(192-t.height)//2),t); ic.resize((48,48),Image.LANCZOS).save(f'{cia}/icon48.png')
def lettering(i,to):
    t=np.asarray(fit(i,390,256)).astype(int).copy(); t[t[...,3]<8]=(0x40,0x68,0x70,0); p=np.zeros((256,512,4),int); p[...,:3]=(0x40,0x68,0x70); p[:t.shape[0],:t.shape[1]]=t
    n=(p*15+127)//255; q=(n[...,0]<<12|n[...,1]<<8|n[...,2]<<4|n[...,3]).astype('<u2').tobytes(); open(to,'wb').write(struct.pack('<I',len(q))+zlib.compress(q,9)); print(t.shape)
lettering(lo,f'{rom}/logo.tex')
