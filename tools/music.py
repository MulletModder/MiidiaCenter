# Four original example songs, synthesised from scratch. usage: music.py OUT_DIR
import numpy as np, sys, subprocess, os
from PIL import Image,ImageDraw
SR=32000; out=sys.argv[1]; os.makedirs(out,exist_ok=True); rng=np.random.default_rng(7)
def f(n): return 440*2**((n-69)/12)
class T:
    def __init__(s,sec): s.b=np.zeros((int(sec*SR)+SR*3,2),np.float32); s.n=int(sec*SR)
    def add(s,t,x,g=1,p=0):
        i=int(t*SR); x=x[:max(0,len(s.b)-i)]; s.b[i:i+len(x),0]+=x*g*min(1,1-p); s.b[i:i+len(x),1]+=x*g*min(1,1+p)
def tt(d): return np.arange(int(d*SR))/SR
def env(t,a,d,r): return np.minimum(1,t/a)*np.exp(-t/d)*np.clip((t[-1]-t)/r,0,1)
def ep(n,d,v=1):
    t=tt(d+.5); w=2*np.pi*f(n); return v*env(t,.004,1.1,.3)*(np.sin(w*t+1.1*np.exp(-t*3)*np.sin(w*t))+.25*np.exp(-t*9)*np.sin(w*14*t)*.3)*(1+.12*np.sin(2*np.pi*4.6*t))
def bell(n,d,v=1): t=tt(d+1); w=2*np.pi*f(n); return v*np.exp(-t*2.6)*np.minimum(1,t/.002)*(np.sin(w*t)+.35*np.sin(w*2.76*t)*np.exp(-t*6)+.18*np.sin(w*5.4*t)*np.exp(-t*12))
def bass(n,d,v=1): t=tt(d); w=2*np.pi*f(n); return v*env(t,.008,.9,.06)*(np.sin(w*t)+.3*np.sin(2*w*t)+.08*np.sin(3*w*t))
def pad(n,d,v=1):
    t=tt(d+1.5); y=0
    for det in(-.07,0,.06): 
        w=2*np.pi*f(n+det); y=y+sum(np.sin(w*k*t+k*det*9)/k**1.7 for k in range(1,6))
    return v*y/3*np.minimum(1,t/1.2)*np.clip((t[-1]-t)/1.5,0,1)
def pulse(n,d,v=1,duty=.25):
    t=tt(d); p=(f(n)*t)%1; nh=int(min(24,SR/2/f(n)-1)); y=sum(np.sin(np.pi*k*duty)*np.cos(2*np.pi*k*p)/k for k in range(1,nh+1)); return v*y*env(t,.003,.35,.02)
def tri(n,d,v=1): t=tt(d); p=(f(n)*t)%1; return v*(4*np.abs(p-.5)-1)*np.clip((d-t)/.02,0,1)
def lp(x,k):
    n=max(1,int(k)); return np.convolve(x,np.ones(n)/n,'same').astype(np.float32)
def kick(v=1): t=tt(.35); return v*np.sin(2*np.pi*(45*t+38*(1-np.exp(-t*28))/28*3))*np.exp(-t*11)
def snare(v=1): t=tt(.25); return v*(lp(rng.standard_normal(len(t)),3)*np.exp(-t*17)*.8+np.sin(2*np.pi*185*t)*np.exp(-t*26)*.5)
def hat(v=1,d=28): t=tt(.12); x=rng.standard_normal(len(t)); return v*(x-lp(x,4))*np.exp(-t*d*2)
def verb(b,mix=.25,ln=1.6):
    t=tt(ln); o=b.copy()
    for c in(0,1):
        ir=lp(rng.standard_normal(len(t)),4)*np.exp(-t*4.2/ln*1.3); ir/=np.sqrt((ir**2).sum()); n=1
        while n<len(b)+len(ir): n*=2
        o[:,c]+=mix*np.fft.irfft(np.fft.rfft(b[:,c],n)*np.fft.rfft(ir,n),n)[:len(b)]
    return o
def cover(name,bg,fn): im=Image.new('RGB',(1024,1024),bg); fn(ImageDraw.Draw(im)); im.resize((256,256),Image.LANCZOS).save(f'/tmp/{name}.png')
def done(tr,name,title,cov,fmt,mix,ln=1.6):
    b=verb(tr.b,mix,ln); n=tr.n; b=b[:n+SR*2]; fade=np.clip((n+SR*2-np.arange(len(b)))/(SR*3),0,1)[:,None]; b=np.tanh(b/np.abs(b).max()*1.5)*fade*.86
    raw=(b*32767).astype('<i2').tobytes(); c={'mp3':['-c:a','libmp3lame','-b:a','128k'],'m4a':['-c:a','aac','-b:a','128k'],'ogg':['-c:a','libvorbis','-q:a','4']}[fmt]
    a=['ffmpeg','-v','error','-y','-f','s16le','-ar',str(SR),'-ac','2','-i','-']
    if fmt!='ogg': a+=['-i',cov,'-map','0:a','-map','1:v','-c:v','mjpeg','-q:v','3','-disposition:v','attached_pic']
    subprocess.run(a+c+['-metadata','title='+title,'-metadata','artist=Mii-dia Center',f'{out}/{name}.{fmt}'],input=raw,check=True); print(name,round(len(b)/SR),'s')
# 1 Lamplight: slow electric piano over soft drums
bt=60/76; S=T(bt*4*18); sw=.17*bt
CH=[(50,(65,69,72,76)),(43,(65,69,71,74)),(48,(64,67,71,74)),(45,(64,67,72,76)),(41,(64,67,69,72)),(40,(62,67,71,74)),(38,(65,69,72,77)),(43,(65,69,71,77))]
mel=[(0,76),(1.5,74),(2,72),(3.5,69),None,(0,71),(1,72),(2.5,74),None,(0,79),(1.5,76),(2.5,74),(3,71),None,(.5,72),(1,76),(2,81),(3.5,79),None,(0,77),(1.5,76),(2,72),None,(0,74),(1,71),(2.5,67),None,(0,69),(.5,72),(1,77),(2.5,76),None,(0,74),(2,71),None]
bars=[[]]; 
for m in mel: bars.append([]) if m is None else bars[-1].append(m)
for b in range(18):
    t0=b*4*bt; r,c=CH[b%8]
    for q,v in((0,.17),(1.5,.11),(2.75,.12)):
        for j,n in enumerate(c): S.add(t0+q*bt+j*.012,ep(n,bt*1.6,v),.8,(j-1.5)*.2)
    for q in(0,1.5,2.5): S.add(t0+q*bt,bass(r-(12 if r>47 else 0)+(7 if q==2.5 else 0),bt*1.1,.36))
    if b>=2 and b<17:
        for q in(0,2.25): S.add(t0+q*bt,kick(.5))
        for q in(1,3): S.add(t0+q*bt+.012,snare(.2))
        for h in range(8): S.add(t0+h*.5*bt+(sw if h%2 else 0),hat(.05+.03*(h%2)),1,.3)
    if b>=4 and b%8<8 and (b//4)%2==1:
        for q,n in bars[b%8]: S.add(t0+q*bt+.01,ep(n,bt*1.4,.24),1,.15)
S.b+=(lp(rng.standard_normal(len(S.b)),6)*.004)[:,None]
def c1(d):
    d.rectangle([0,700,1024,1024],fill='#3a2219'); d.polygon([(300,150),(724,150),(860,470),(164,470)],fill='#ffd07a'); d.rectangle([492,470,532,760],fill='#c79a45'); d.ellipse([360,730,664,800],fill='#c79a45'); d.polygon([(164,470),(860,470),(1024,700),(0,700)],fill='#7d5240')
cover('c1','#27376b',c1); done(S,'Lamplight','Lamplight','/tmp/c1.png','mp3',.22)
# 2 Revolving Room: music box waltz
bt=60/138; S=T(bt*3*40); W=[(48,(64,67)),(43,(62,67)),(45,(60,64)),(40,(59,64)),(41,(60,65)),(48,(60,64)),(38,(60,65)),(43,(59,65))]
M=[[(0,84),(2,83)],[(0,79),(1,81),(2,83)],[(0,84),(2,81)],[(0,76)],[(0,81),(1,79),(2,77)],[(0,79),(2,76)],[(0,77),(1,76),(2,74)],[(0,71),(2,74)],[(0,72),(1,76),(2,79)],[(0,86),(2,83)],[(0,84),(1,81),(2,76)],[(0,79),(2,83)],[(0,81),(1,84),(2,89)],[(0,88),(2,84)],[(0,81),(1,83),(2,79)],[(0,84)]]
for b in range(40):
    t0=b*3*bt; r,c=W[b%8]; S.add(t0,bass(r,bt*2.4,.26))
    for q in(1,2): 
        for n in c: S.add(t0+q*bt,ep(n,bt*.7,.10),1,-.2)
    if b>=4 and b<38:
        for q,n in M[(b-4)%16]: S.add(t0+q*bt,bell(n,bt*1.5,.2),1,.2); 
        if b>=20:
            for q in range(6): S.add(t0+q*.5*bt,bell((c+(r+24,))[q%3]+12,bt*.4,.045),1,-.4)
def c2(d):
    for i,c in enumerate(('#e0a42e','#c2492f','#f3e9d2','#1f5a5c','#e0a42e')): r=440-i*88; d.ellipse([512-r,512-r,512+r,512+r],fill=c)
    d.pieslice([72,72,952,952],-20,20,fill='#10282b'); d.ellipse([462,462,562,562],fill='#10282b')
cover('c2','#10282b',c2); done(S,'Revolving Room','Revolving Room','/tmp/c2.png','m4a',.35,2.2)
# 3 High Score: chiptune
bt=60/150; S=T(bt*4*28); P=[(45,(69,72,76)),(41,(65,69,72)),(48,(67,72,76)),(43,(67,71,74))]
L1=[(0,81),(.5,81),(1,84),(1.5,83),(2,81),(3,76)],[(0,77),(.5,79),(1,81),(2,84),(3,81)],[(0,79),(.5,79),(1,84),(1.5,86),(2,88),(3,84)],[(0,86),(1,83),(2,79),(2.5,81),(3,83)]
L2=[(0,88),(.75,86),(1.5,84),(2.5,81),(3,84)],[(0,89),(.75,88),(1.5,84),(2.5,81)],[(0,91),(.75,88),(1.5,84),(2.5,79),(3,84)],[(0,86),(.5,86),(1,88),(1.5,86),(2,83),(3,79)]
for b in range(28):
    t0=b*4*bt; r,c=P[b%4]
    for q in range(8): S.add(t0+q*.5*bt,tri(r-12+(12 if q%2 else 0),bt*.42,.30))
    if b>=2:
        for q in range(16): S.add(t0+q*.25*bt,pulse(c[q%3]+(12 if q%8>5 else 0),bt*.24,.06,.5),1,-.35)
    if b>=4 and b<26:
        for q,n in (L1 if (b//4)%2 else L2)[b%4]: S.add(t0+q*bt,pulse(n,bt*.7,.17,.25),1,.1); S.add(t0+(q+.75)*bt,pulse(n,bt*.4,.05,.25),1,.5)
        for q in(0,1.5,2): S.add(t0+q*bt,kick(.42))
        for q in(1,3): S.add(t0+q*bt,snare(.26))
        for q in range(8): S.add(t0+q*.5*bt,hat(.07))
def c3(d):
    pat=["..X.....X..","...X...X...","..XXXXXXX..",".XX.XXX.XX.","XXXXXXXXXXX","X.XXXXXXX.X","X.X.....X.X","...XX.XX..."]
    for y,row in enumerate(pat):
        for x,ch in enumerate(row):
            if ch=='X': d.rectangle([116+x*72,220+y*72,116+x*72+70,220+y*72+70],fill='#5fd3a0')
cover('c3','#5d2160',c3); done(S,'High Score','High Score','/tmp/c3.png','mp3',.08,.8)
# 4 Rain on the Shelf: ambient
S=T(76); C=[(38,(57,62,66,69)),(35,(54,59,62,69)),(43,(59,62,67,74)),(33,(57,61,64,71))]
for i in range(8):
    t0=i*9.5; r,c=C[i%4]; S.add(t0,pad(r+12,9.5,.18)); 
    for j,n in enumerate(c): S.add(t0+j*.3,pad(n,9.2,.09),1,(j-1.5)*.4)
    for k in range(7): S.add(t0+rng.uniform(.5,9),bell(int(rng.choice(c))+int(rng.choice([12,24])),2,rng.uniform(.03,.08)),1,rng.uniform(-.7,.7))
n=len(S.b); 
for c in(0,1):
    x=rng.standard_normal(n); S.b[:,c]+=(lp(x,5)-lp(x,40))*.035*(1+.3*np.sin(np.arange(n)/SR*.4+c))
    dr=(rng.random(n)<.0006)*rng.uniform(.1,.6,n); S.b[:,c]+=np.convolve(dr,np.exp(-np.arange(300)/45)*np.sin(np.arange(300)*.55),'same')*.10
done(S,'Rain on the Shelf','Rain on the Shelf',None,'ogg',.4,2.8)
