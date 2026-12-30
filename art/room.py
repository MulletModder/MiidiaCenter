# Builds and bakes the Mii-dia Center room. usage: python room.py OUT_DIR [samples] [size]
import bpy, math, sys, os, struct, random
import numpy as np
from mathutils import Vector
OUT=sys.argv[1]; SPP=int(sys.argv[2]) if len(sys.argv)>2 else 96; SIZE=int(sys.argv[3]) if len(sys.argv)>3 else 1024
random.seed(4)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.device='CPU'
R=2.2; H=2.7
def lin(h):
    h=h.lstrip('#'); c=[int(h[i:i+2],16)/255 for i in (0,2,4)]
    return tuple(x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4 for x in c)+(1,)
mats={}
def mat(name,a,b=None,kind='flat',scale=(1,1,1),emit=0,lo=.35,hi=.65):
    if name in mats: return mats[name]
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); d=nt.nodes.new('ShaderNodeBsdfDiffuse')
    if emit:
        e=nt.nodes.new('ShaderNodeEmission'); e.inputs[0].default_value=lin(a); e.inputs[1].default_value=emit
        nt.links.new(e.outputs[0],out.inputs[0]); mats[name]=m; return m
    nt.links.new(d.outputs[0],out.inputs[0]); d.inputs[0].default_value=lin(a)
    if b:
        g=nt.nodes.new('ShaderNodeNewGeometry'); mp=nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=scale
        nt.links.new(g.outputs['Position'],mp.inputs[0])
        if kind=='noise': t=nt.nodes.new('ShaderNodeTexNoise'); t.inputs['Scale'].default_value=1; t.inputs['Detail'].default_value=4; fac=t.outputs[0]
        elif kind=='check': t=nt.nodes.new('ShaderNodeTexChecker'); t.inputs['Scale'].default_value=1; fac=t.outputs[1]
        nt.links.new(mp.outputs[0],t.inputs[0])
        cr=nt.nodes.new('ShaderNodeValToRGB'); cr.color_ramp.elements[0].position=lo; cr.color_ramp.elements[1].position=hi
        cr.color_ramp.elements[0].color=lin(a); cr.color_ramp.elements[1].color=lin(b)
        nt.links.new(fac,cr.inputs[0]); nt.links.new(cr.outputs[0],d.inputs[0])
    mats[name]=m; return m
# wood with the grain along a blender axis
def wood(ax,tone=0):
    s=[34,34,34]; s[ax]=1.6
    p=[('#5a3420','#8a5836'),('#3a2219','#5c3a28'),('#a06f42','#c4935e'),('#6d4428','#7f5232')][tone]
    return mat(f'wood{ax}{tone}',p[0],p[1],'noise',s,lo=.3,hi=.7)
groups={'shell':[],'walls':[],'a':[],'b':[]}
def st(k,u,v,d):   # station space -> blender space
    a=k*math.pi/2; lx,lz=math.sin(a),-math.cos(a); rx,rz=math.cos(a),math.sin(a)
    x=lx*(R-d)+rx*u; z=lz*(R-d)+rz*u
    return (x,-z,v)
def mesh(g,vs,fs,m,res=1):
    me=bpy.data.meshes.new('m'); me.from_pydata(vs,[],fs); me.materials.append(m); me.update()
    o=bpy.data.objects.new('o',me); sc.collection.objects.link(o); o['res']=res; groups[g].append(o); return o
def box(g,k,u0,u1,v0,v1,d0,d1,m,skip='',res=1):
    P=[st(k,u,v,d) for d in(d0,d1) for v in(v0,v1) for u in(u0,u1)]
    F={'B':(0,2,3,1),'F':(4,5,7,6),'L':(0,4,6,2),'R':(1,3,7,5),'D':(0,1,5,4),'U':(2,6,7,3)}
    return mesh(g,P,[f for n,f in F.items() if n not in skip],m,res)
def cyl(g,k,u,d,v0,v1,r0,r1,m,n=14,cap='U',res=1):
    P=[];F=[]
    for i in range(n):
        a=2*math.pi*i/n
        P.append(st(k,u+math.cos(a)*r0,v0,d+math.sin(a)*r0)); P.append(st(k,u+math.cos(a)*r1,v1,d+math.sin(a)*r1))
    for i in range(n):
        j=(i+1)%n; F.append((2*i,2*i+1,2*j+1,2*j))
    if 'U' in cap: F.append(tuple(2*i+1 for i in range(n))[::-1])
    if 'D' in cap: F.append(tuple(2*i for i in range(n)))
    return mesh(g,P,F,m,res)
def lathe(g,k,u,d,prof,m,n=14):
    P=[];F=[]
    for r,v in prof:
        for i in range(n):
            a=2*math.pi*i/n; P.append(st(k,u+math.cos(a)*r,v,d+math.sin(a)*r))
    for q in range(len(prof)-1):
        for i in range(n):
            j=(i+1)%n; F.append((q*n+i,(q+1)*n+i,(q+1)*n+j,q*n+j))
    return mesh(g,P,F,m)
def ball(g,k,u,v,d,r,m,n=14):
    return lathe(g,k,u,d,[(max(.001,r*math.sin(math.pi*i/8)),v-r*math.cos(math.pi*i/8)) for i in range(9)],m,n)
def leaf(g,k,u,v,d,ang,L,W,m,droop=.6,up=.9):
    P=[];F=[];n=5
    for i in range(n+1):
        t=i/n; r=L*t*(1-.15*t); h=v+L*up*t-L*droop*t*t*1.3; w=W*math.sin(math.pi*min(1,.12+t*.88))
        cu,cd=math.cos(ang),math.sin(ang)
        P.append(st(k,u+cu*r-cd*w,h,d+cd*r+cu*w)); P.append(st(k,u+cu*r+cd*w,h,d+cd*r-cu*w))
    for i in range(n): F.append((2*i,2*i+1,2*i+3,2*i+2))
    o=mesh(g,P,F,m); o['two']=1; return o
teal=mat('teal','#1f5a5c','#256668','noise',(3,3,3)); clay=mat('clay','#a9573a','#b8654a','noise',(3,3,3))
cream=mat('cream','#e9dcc0'); dark=mat('dark','#1b1c22'); black=mat('black','#0b0b0e'); brass=mat('brass','#c79a45')
white=mat('white','#d9d4c8'); green=mat('green','#3f7d43','#5c9a4c','noise',(9,9,9)); navy=mat('navy','#22305c'); red=mat('red','#b23a34'); mustard=mat('mustard','#d9a02f')
grey=mat('grey','#4a4d57'); pot=mat('pot','#cf7a4b','#bd6a3e','noise',(8,8,30)); paper=mat('paper','#efe6cf')
# ---- shell
fl=mat('floor','#6b4327','#96653c','noise',(26,1.4,1)); ceil=mat('ceil','#d8ccb2')
mesh('shell',[(-R,-R,0),(R,-R,0),(R,R,0),(-R,R,0)],[(0,1,2,3)],fl,.8)
for i in range(1,18):  # board gaps
    x=-R+i*4.4/18; mesh('shell',[(x-.004,-R,.001),(x+.004,-R,.001),(x+.004,R,.001),(x-.004,R,.001)],[(0,1,2,3)],black,.25)
mesh('shell',[(-R,-R,H),(-R,R,H),(R,R,H),(R,-R,H)],[(0,1,2,3)],ceil,.35)
for k in range(4):
    w=teal if k%2==0 else clay
    if k==0:
        for a,b in((-2.2,-2.04),(-1.4,1.4),(2.04-.64,1.4),(2.04,2.2)):
            if b>a: mesh('walls',[st(k,a,.8,0),st(k,b,.8,0),st(k,b,H,0),st(k,a,H,0)],[(0,1,2,3)],w)
        for s in(-1,1):
            a,b=sorted((s*1.4,s*2.04))
            mesh('walls',[st(k,a,.8,0),st(k,b,.8,0),st(k,b,.95,0),st(k,a,.95,0)],[(0,1,2,3)],w)
            mesh('walls',[st(k,a,2.15,0),st(k,b,2.15,0),st(k,b,H,0),st(k,a,H,0)],[(0,1,2,3)],w)
    else: mesh('walls',[st(k,-R,.8,0),st(k,R,.8,0),st(k,R,H,0),st(k,-R,H,0)],[(0,1,2,3)],w)
    wd=mat('wains','#3c2a22','#4a342a','noise',(20,20,1.5))
    mesh('walls',[st(k,-R,0,.002),st(k,R,0,.002),st(k,R,.8,.002),st(k,-R,.8,.002)],[(0,1,2,3)],wd,.7)
    box('walls',k,-R,R,.8,.85,0,.035,wood(0 if k%2==0 else 1,0),'BLR')
    box('walls',k,-R,R,0,.1,0,.025,wood(0 if k%2==0 else 1,1),'BLRD')
    box('walls',k,-R,R,H-.08,H,0,.05,cream,'BLRU',.6)
    for i in range(9):
        u=-R+(i+.5)*4.4/9
        if k==0 and abs(u)<1.3: continue
        box('walls',k,u-.17,u+.17,.2,.7,0,.012,mat('wains2','#46322a','#573e32','noise',(20,20,1.5)),'B',.8)
# windows on the bookcase wall: evening sky
sky=bpy.data.materials.new('sky'); sky.use_nodes=True; nt=sky.node_tree; nt.nodes.clear()
g=nt.nodes.new('ShaderNodeNewGeometry'); sp=nt.nodes.new('ShaderNodeSeparateXYZ'); mr=nt.nodes.new('ShaderNodeMapRange'); cr=nt.nodes.new('ShaderNodeValToRGB'); e=nt.nodes.new('ShaderNodeEmission'); o=nt.nodes.new('ShaderNodeOutputMaterial')
mr.inputs[1].default_value=.95; mr.inputs[2].default_value=2.15
E=cr.color_ramp.elements; E[0].color=lin('#f2915a'); E[1].color=lin('#1d2a5e'); x=E.new(.3); x.color=lin('#c9617a'); x=E.new(.6); x.color=lin('#5b478f')
nt.links.new(g.outputs['Position'],sp.inputs[0]); nt.links.new(sp.outputs[2],mr.inputs[0]); nt.links.new(mr.outputs[0],cr.inputs[0]); nt.links.new(cr.outputs[0],e.inputs[0]); e.inputs[1].default_value=1.0; nt.links.new(e.outputs[0],o.inputs[0])
for s in(-1,1):
    a,b=sorted((s*1.4,s*2.04))
    mesh('walls',[st(0,a,.95,-.08),st(0,b,.95,-.08),st(0,b,2.15,-.08),st(0,a,2.15,-.08)],[(0,1,2,3)],sky)
    hill=mat('hill','#231a35',emit=1)
    P=[st(0,a,.95,-.075),st(0,b,.95,-.075)]; n=8
    P+= [st(0,b+(a-b)*i/n,1.17+.07*math.sin(i*1.3+s)+.03*math.sin(i*3.1),-.075) for i in range(n+1)]
    mesh('walls',P,[tuple(range(len(P)))],hill)
    for i in range(9):
        u=random.uniform(a+.05,b-.05);v=random.uniform(1.75,2.1);q=.006
        mesh('walls',[st(0,u-q,v-q,-.07),st(0,u+q,v-q,-.07),st(0,u+q,v+q,-.07),st(0,u-q,v+q,-.07)],[(0,1,2,3)],mat('star','#fff3d0',emit=1.6),2)
    for (u0,u1,v0,v1) in((a-.05,a,.9,2.2),(b,b+.05,.9,2.2),(a,b,2.15,2.2),(a-.05,b+.05,.88,.95)):
        box('walls',0,u0,u1,v0,v1,-.08,.05,wood(2,2),'B')
    box('walls',0,(a+b)/2-.014,(a+b)/2+.014,.95,2.15,-.07,-.03,wood(2,2),'BUD'); box('walls',0,a,b,1.6,1.63,-.07,-.03,wood(0,2),'BLR')
# rug
def disc(r,z,m,n=40): mesh('shell',[(math.cos(2*math.pi*i/n)*r,math.sin(2*math.pi*i/n)*r,z) for i in range(n)],[tuple(range(n))],m,.8)
disc(1.25,.012,mustard); disc(1.17,.014,navy); disc(.95,.016,mat('rug','#c2492f','#a93c2a','noise',(40,40,1))); disc(.62,.018,cream); disc(.55,.02,navy)
# ---- 0 bookcase
wx=wood(0,0); wz=wood(2,0); bk=mat('bkback','#3d2417','#4c2e1d','noise',(30,30,1.5)); D=.32
box('a',0,-1.2,1.2,.1,2.04,0,.012,bk,'BLRUD')
for u0,u1 in((-1.25,-1.2),(1.2,1.25)): box('a',0,u0,u1,0,2.04,0,D,wz,'BD')
box('a',0,-1.29,1.29,2.04,2.10,0,D+.03,wx,'B')
for v in(.47,.925,1.275,1.625): box('a',0,-1.2,1.2,v,v+.025,.012,D-.01,wx,'BLR')
for v0,v1 in((.95,1.275),(1.3,1.625),(1.65,2.04)): box('a',0,-.0125,.0125,v0,v1,.012,D-.02,wz,'BUD')
box('a',0,-1.2,1.2,0,.08,0,D-.03,wood(0,1),'BLRD')
for i in range(4):
    u=-1.2+i*.6; box('a',0,u+.008,u+.592,.09,.462,.2,D,wz,'BUD'); box('a',0,u+.07,u+.53,.15,.40,D,D+.008,wood(2,3),'B')
    ball('a',0,u+(.54 if i%2==0 else .06),.28,D+.022,.016,brass,8)
box('a',0,-1.2,1.2,.52,.535,D-.03,D-.018,brass,'BLR')   # comic rail
# decor (left halves of the top and lower rows)
lathe('a',0,-1.02,.17,[(.03,1.65),(.075,1.70),(.085,1.76),(.05,1.84),(.03,1.88),(.04,1.91)],mat('vase','#2f7f86'))
cyl('a',0,-.66,.17,1.65,1.665,.07,.07,brass); lathe('a',0,-.66,.17,[(.02,1.665),(.02,1.69),(.075,1.71),(.085,1.76),(.07,1.81),(.03,1.83)],mat('teapot','#c2492f'))
lathe('a',0,-.66,.17,[(.03,1.83),(.02,1.845),(.012,1.86),(.001,1.865)],brass)
ball('a',0,-.27,1.835,.17,.105,mat('globe','#2b6ca3','#5f9a52','noise',(11,11,11),lo=.5,hi=.54),18); cyl('a',0,-.27,.17,1.65,1.735,.07,.015,brass)
cyl('a',0,-1.03,.17,.95,1.05,.07,.085,mat('sagepot','#7d9a72'))
for i in range(9): leaf('a',0,-1.03,1.04,.17,i*2.4,.10+.04*(i%3),.018,green,droop=.3,up=1.6)
box('a',0,-.8,-.42,.95,.965,.1,.25,wood(0,2),'BD'); box('a',0,-.78,-.44,.985,1.2,.14,.155,brass); box('a',0,-.765,-.455,1.0,1.185,.155,.157,mat('photo','#e2a45f','#5b478f','noise',(5,5,9)),'B')
cyl('a',0,-.2,.17,.95,1.06,.055,.075,pot)
for i in range(11): leaf('a',0,-.2,1.05,.17,i*2.4,.13+.05*(i%3),.02,green,droop=.75)
box('a',0,.45,.95,2.1,2.3,.05,.28,mat('crate','#b98a55','#a57845','noise',(3,3,30)),'BD'); 
cyl('a',0,-.7,.17,2.1,2.24,.08,.1,white)
for i in range(13): leaf('a',0,-.7,2.22,.17,i*2.4,.22+.08*(i%3),.035,green,droop=.9)
# ---- 1 TV
for u0,u1 in((-1.0,1.0),): box('a',1,u0,u1,.14,.52,.04,.46,wood(1,0),'BD')
for u in(-.9,.9):
    for d in(.1,.4): cyl('a',1,u,d,0,.14,.015,.025,brass,8,'')
for i in range(3):
    u=-.97+i*.655; box('a',1,u,u+.63,.18,.48,.46,.468,wood(1,3) if i!=1 else dark,'B')
    if i!=1: ball('a',1,u+.315,.33,.48,.016,brass,8)
box('a',1,-.2,.2,.52,.545,.12,.36,dark,'BD'); box('a',1,-.05,.05,.545,.74,.2,.25,dark,'UD')
box('a',1,-.70,.70,.72,1.53,.17,.24,black,'')         # TV body; the live screen sits at d=.245
box('a',1,-.71,.71,.70,.735,.165,.25,grey,'B'); 
box('a',1,-.45,.45,.545,.60,.30,.40,grey,'BD')     # sound bar
box('a',1,-.94,-.66,.52,.60,.1,.36,white,'BD'); box('a',1,-.90,-.70,.60,.63,.14,.32,dark,'BD')
cyl('a',1,.78,.24,.52,.60,.05,.065,mat('sagepot','#7d9a72'))
for i in range(9): leaf('a',1,.78,.59,.24,i*2.4,.10+.04*(i%3),.02,green,droop=.4,up=1.4)
cyl('a',1,1.0+.35,.4,0,.32,.13,.17,white)
for i in range(17): leaf('a',1,1.35,.32,.4,i*2.4,.45+.18*(i%3),.06,green,droop=.55,up=1.5)
box('a',1,-1.95,-1.25,1.28,1.32,0,.2,wood(1,2),'B')
lathe('a',1,-1.78,.1,[(.035,1.32),(.06,1.36),(.05,1.42),(.025,1.46),(.03,1.48)],mustard)
cyl('a',1,-1.42,.1,1.32,1.36,.08,.08,grey); cyl('a',1,-1.42,.1,1.36,1.365,.03,.03,brass)
def poster(k,u,v,w,h,c1,c2,c3,sun=True):
    box('b' if k>1 else 'a',k,u-w/2-.025,u+w/2+.025,v-h/2-.025,v+h/2+.025,0,.025,wood(2,1),'B')
    box('b' if k>1 else 'a',k,u-w/2,u+w/2,v-h/2,v+h/2,.025,.027,c1,'B')
    gg='b' if k>1 else 'a'
    if sun:
        n=20; mesh(gg,[st(k,u+math.cos(2*math.pi*i/n)*w*.27,v+h*.12+math.sin(2*math.pi*i/n)*w*.27,.029) for i in range(n)],[tuple(range(n))],c2,1.2)
    mesh(gg,[st(k,u-w/2,v-h/2,.031),st(k,u+w/2,v-h/2,.031),st(k,u+w/2,v-h*.18,.031),st(k,u+w*.15,v-h*.02,.031),st(k,u-w*.15,v-h*.2,.031),st(k,u-w/2,v-h*.08,.031)],[(0,1,2,3,4,5)],c3,1.2)
poster(1,1.45,1.75,.5,.7,cream,red,navy)
# ---- 2 music corner
box('b',2,-.85,.85,.16,.72,.04,.5,wood(0,0),'BD')
for u in(-.75,.75):
    for d in(.1,.44): cyl('b',2,u,d,0,.16,.015,.025,brass,8,'')
box('b',2,-.8,-.28,.22,.68,.5,.505,black,'B'); box('b',2,.28,.8,.22,.68,.5,.505,black,'B')
for s in(-.8,.28):   # record sleeves in the cubbies
    for i in range(17): box('b',2,s+.01+i*.0295,s+.01+i*.0295+.022,.225,.60+.03*((i*7)%3),.503,.512,(red,mustard,navy,cream,teal,pot,white)[(i*5)%7],'B')
box('b',2,-.25,.25,.2,.44,.5,.508,wood(0,3),'B'); box('b',2,-.25,.25,.46,.69,.5,.508,wood(0,3),'B')
for v in(.32,.575): ball('b',2,0,v,.52,.016,brass,8)
box('b',2,-.27,.21,.72,.80,.08,.46,wood(0,2),'BD'); box('b',2,-.255,.195,.80,.808,.095,.445,dark,'BD')  # turntable, platter centre u=-.07 d=.27 v=.82
cyl('b',2,-.07,.27,.808,.818,.16,.16,grey,28)
cyl('b',2,.155,.15,.808,.84,.022,.018,brass,10); cyl('b',2,.155,.40,.808,.822,.014,.012,brass,10)
box('b',2,.34,.76,.72,.86,.08,.42,white,'BD'); box('b',2,.36,.74,.735,.845,.42,.424,dark,'B')           # amp, live meter at d=.426
cyl('b',2,-.6,.27,.72,.80,.055,.055,mat('mug','#e4e0d2'),14); 
for s in(-1,1):
    c=s*1.22; box('b',2,c-.18,c+.18,.06,1.12,.08,.42,wood(2,1),'BD'); box('b',2,c-.165,c+.165,.075,1.105,.42,.425,dark,'B')
    for v,r in((.36,.125),(.70,.1),(.95,.05)):
        n=20
        for rr,m,dd in((r,grey,.427),(r*.86,black,.429),(r*.35,mat('cone','#8d8f99'),.432)):
            mesh('b',[st(2,c+math.cos(2*math.pi*i/n)*rr,v+math.sin(2*math.pi*i/n)*rr,dd) for i in range(n)],[tuple(range(n))],m)
box('b',2,-.36,.36,1.2,1.92,0,.03,wood(2,1),'B'); box('b',2,-.33,.33,1.23,1.89,.03,.032,dark,'B')   # now playing frame, live at d=.034
poster(2,-1.25,1.75,.46,.62,mustard,cream,red); poster(2,1.25,1.75,.46,.62,navy,mustard,teal)
# ---- 3 arcade cabinet + chalk board
AC=-.95; prof=[(0,.05),(0,1.95),(.42,1.95),(.46,1.72),(.34,1.62),(.30,1.06),(.62,.92),(.62,.84),(.50,.78),(.50,.05)]
for s in(-1,1):
    for q,m in((0,mat('arcside','#7c2d6b','#5d2160','noise',(1,1,6))),):
        P=[st(3,AC+s*.33,v,d) for d,v in prof]+[st(3,AC+s*.30,v,d) for d,v in prof]; n=len(prof)
        F=[tuple(range(n)) if s<0 else tuple(range(n))[::-1], tuple(range(n,2*n))[::-1] if s<0 else tuple(range(n,2*n))]+[((i,(i+1)%n,n+(i+1)%n,n+i) if s>0 else (i,n+i,n+(i+1)%n,(i+1)%n)) for i in range(n)]
        o=mesh('b',P,F,m); o['two']=1
def slab(d0,v0,d1,v1,m,w=.30):
    o=mesh('b',[st(3,AC-w,v0,d0),st(3,AC+w,v0,d0),st(3,AC+w,v1,d1),st(3,AC-w,v1,d1)],[(0,1,2,3)],m); o['two']=1
slab(.47,.05,.47,.80,dark); slab(.60,.84,.60,.915,mustard); slab(.60,.915,.30,1.05,mat('panel','#2a2450')); slab(.29,1.05,.33,1.62,black); slab(.33,1.62,.45,1.72,dark); slab(.45,1.72,.41,1.94,mat('marquee','#ffb238',emit=1.3)); slab(.41,1.94,0,1.94,dark)
box('b',3,AC-.09,AC+.09,.38,.62,.47,.48,grey,'B'); box('b',3,AC-.06,AC-.05,.45,.55,.48,.485,mat('coin','#ff5a3c',emit=2),'B'); box('b',3,AC+.05,AC+.06,.45,.55,.48,.485,mat('coin','#ff5a3c',emit=2),'B')
cyl('b',3,AC-.17,.47,.96,1.05,.008,.008,black,8); ball('b',3,AC-.17,1.065,.47,.024,red,10)
for i,(u,m) in enumerate(((.02,red),(.10,mustard),(.18,mat('btn','#3fa7a0')))): cyl('b',3,AC+u,.47,.97,.995,.024,.022,m,12)
for s in range(3): box('b',3,AC-.1+s*.0,AC-.1+s*.0+.001,.1,.101,.1,.101,dark)
box('b',3,-.12,1.32,1.08,2.02,0,.03,wood(1,2),'B'); box('b',3,-.07,1.27,1.13,1.97,.03,.032,mat('slate','#22382f','#2c473b','noise',(5,5,5)),'B')   # chalk board, live text at d=.034
box('b',3,-.02,1.22,1.06,1.085,.03,.09,wood(1,2),'B'); box('b',3,.1,.2,1.085,1.10,.045,.06,white,'BD'); box('b',3,.3,.38,1.085,1.10,.045,.06,mustard,'BD'); box('b',3,.8,.95,1.085,1.115,.04,.08,navy,'BD')
box('b',3,.0,1.2,.44,.49,.02,.42,wood(1,0),'B')
for u in(.03,1.13): box('b',3,u,u+.04,0,.44,.05,.09,wood(2,0),'BUD'); box('b',3,u,u+.04,0,.44,.35,.39,wood(2,0),'BUD')
cyl('b',3,.27,.22,.49,.505,.14,.15,wood(0,2),20); lathe('b',3,.27,.22,[(.05,.505),(.115,.53),(.12,.57),(.10,.575)],cream)
for i,(u,d,m) in enumerate(((.23,.19,red),(.31,.21,mustard),(.26,.27,green),(.30,.26,red))): ball('b',3,u,.585,d,.042,m,10)
cyl('b',3,.95,.22,.49,.52,.07,.06,brass); cyl('b',3,.95,.22,.52,.70,.012,.012,brass,8); cyl('b',3,.95,.22,.68,.84,.13,.075,mat('shade','#ffd9a0',emit=2.2),18,'')
# armchair (corner between shelf and arcade), floor lamp, bean bag
def corner(cx,cz): return cx,cz
def bx(g,x0,x1,y0,y1,z0,z1,m):   # game coords box
    P=[(x,-z,y) for z in(z0,z1) for y in(y0,y1) for x in(x0,x1)]
    return mesh(g,P,[(0,2,3,1),(4,5,7,6),(0,4,6,2),(1,3,7,5),(0,1,5,4),(2,6,7,3)],m)
def cylw(g,x,z,y0,y1,r0,r1,m,n=16,cap='U'): return cyl(g,0,x,z+R,y0,y1,r0,r1,m,n,cap)
cylw('b',1.85,-1.8+.0,0,.03,.14,.13,brass); cylw('b',1.85,-1.8,.03,1.62,.012,.012,brass,8); cylw('b',1.85,-1.8,1.5,1.78,.2,.13,mat('shade2','#ffdba6',emit=2.4),20,'')
cylw('a',1.72,1.78,0,.3,.17,.2,pot); 
for i in range(19): leaf('a',0,1.72,.3,1.78+R,i*2.4,.6+.2*(i%3),.075,green,droop=.5,up=1.7)
cush=mat('cush','#d0a04a','#c08f3c','noise',(14,14,14))
prof=[(.001,.0),(.3,.0),(.38,.12),(.36,.28),(.24,.42),(.1,.47),(.001,.48)]
lathe('b',0,-1.72,1.72+R,prof,cush,20)
# pendant
cylw('shell',0,0,2.42,2.7,.006,.006,black,6,''); 
for ob in groups['a']+groups['b']+groups['shell']: ob.data.validate()
# ---- lights
def area(loc,size,power,col,rot=(0,0,0)):
    l=bpy.data.lights.new('l','AREA'); l.size=size; l.energy=power; l.color=col; o=bpy.data.objects.new('l',l); o.location=loc; o.rotation_euler=rot; sc.collection.objects.link(o)
def point(x,y,z,power,col,r=.08):
    l=bpy.data.lights.new('l','POINT'); l.energy=power; l.color=col; l.shadow_soft_size=r; o=bpy.data.objects.new('l',l); o.location=(x,-z,y); sc.collection.objects.link(o)
warm=(1,.74,.46)
DAY=os.environ.get('DAY')=='1'   # a second bake with daylight; the app blends between the two
if DAY:
    area((0,0,2.55),2.2,74,(.93,.97,1)); point(1.85,1.64,-1.8,3,warm); x,y,z=st(3,.95,.76,.22); point(x,z,-y,1.5,warm)
    for s in(-1,1): area(st(0,s*1.72,1.55,.12),.9,46,(1,.96,.88),(-math.pi/2,0,0))
    for k in range(4): x,y,z=st(k,0,2.35,.75); area((x,y,z),.9,9,(.97,.98,1))
else:
    area((0,0,2.55),1.1,62,(1,.83,.62))
    point(1.85,1.64,-1.8,17,warm); x,y,z=st(3,.95,.76,.22); point(x,z,-y,9,warm)
    for k in range(4):   # soft picture lights above each station
        x,y,z=st(k,0,2.35,.75); area((x,y,z),.7,9,(1,.86,.68))
x,y,z=st(1,0,1.1,.3); 
W=bpy.data.worlds.new('w'); sc.world=W; W.use_nodes=True; W.node_tree.nodes['Background'].inputs[0].default_value=(.10,.11,.2,1); W.node_tree.nodes['Background'].inputs[1].default_value=.35
sc.view_settings.view_transform='Standard'
# ---- join, drop faces nobody can see, unwrap, bake
sc.cycles.samples=SPP; sc.cycles.max_bounces=5; sc.cycles.use_denoising=False; sc.render.bake.margin=2; sc.render.bake.use_clear=True
dg=bpy.context.evaluated_depsgraph_get()
eyes=[Vector((0,0,1.3)),Vector((0,0,1.0)),Vector((.45,.45,1.35)),Vector((-.45,.45,1.35)),Vector((.45,-.45,1.35)),Vector((-.45,-.45,1.35))]+[Vector(st(k,u,v,1.0)) for k in range(4) for u in(-.6,0,.6) for v in(1.1,1.4)]
out={}
for g,obs in groups.items():
    removed=0
    for o in obs:
        me=o.data; keep=[]
        for p in me.polygons:
            n=p.normal; c=p.center; vis=False; flip=bool(o.get('two')) and (c-Vector((0,0,1.3))).dot(n)>0
            pts=[c]+[c.lerp(me.vertices[i].co,.9) for i in p.vertices]
            for e in eyes:
                for q in pts:
                    dv=q-e
                    if dv.dot(n)>=0 and not o.get('two'): continue
                    L=dv.length; hit,loc,*_=sc.ray_cast(dg,e,dv.normalized(),distance=L+.01)
                    if not hit or (loc-q).length<.012 or (loc-e).length>L-.012: vis=True;break
                if vis:break
            if vis: keep.append(tuple(p.vertices)[::-1] if flip else tuple(p.vertices))
            else: removed+=1
        o['keep']=1
        res=o['res']; vs=[v.co.copy() for v in me.vertices]; m=me.materials[0]
        o['faces']=len(keep)
        nm=bpy.data.meshes.new('k'); nm.from_pydata(vs,[],keep); nm.materials.append(m)
        uv=nm.uv_layers.new(name='UV'); o['_nm']=nm.name
    print(g,'objects',len(obs),'hidden faces dropped',removed)
    # visible-only copies carry the bake; originals stay for lighting but must not double up, so swap them
for g,obs in groups.items():
    for o in list(obs):
        nm=bpy.data.meshes[o['_nm']]
        old=o.data; hid=bpy.data.objects.new('hid',old)   # full geometry still blocks light where the visible part is cut
        o.data=nm
    obs=[o for o in obs if len(o.data.polygons)]
    bpy.ops.object.select_all(action='DESELECT')
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active=obs[0]
    resmap=[];
    for o in obs: resmap+= [o['res']]*len(o.data.polygons)
    bpy.ops.object.join(); J=obs[0]; J.name=g; groups[g]=J
    # own unwrap: planar per connected coplanar face, shelf packed, texel density weighted
    me=J.data; me.update(); uvl=me.uv_layers.active.data
    isl=[]
    from collections import defaultdict
    # merge smooth strips (cylinders etc.): each face its own island is wasteful; quads are kept separate but small ones share a minimum size
    for p,res in zip(me.polygons,resmap):
        n=p.normal; vs=[me.vertices[i].co for i in p.vertices]
        up=Vector((0,0,1)) if abs(n.z)<.9 else Vector((0,1,0))
        t=up.cross(n).normalized(); b=n.cross(t)
        c=[(v.dot(t),v.dot(b)) for v in vs]; mx=min(x for x,_ in c); my=min(y for _,y in c)
        c=[(x-mx,y-my) for x,y in c]; w=max(x for x,_ in c); h=max(y for _,y in c)
        dist=max(.9,(p.center-Vector((0,0,1.25))).length); den=res*2.0/dist
        rot=h>w
        if rot: c=[(y,x) for x,y in c]; w,h=h,w
        isl.append([p,c,w*den,h*den,den])
    import rectpack
    def pack(s,assign=False):
        pk=rectpack.newPacker(mode=rectpack.PackingMode.Offline,pack_algo=rectpack.SkylineBlWm,rotation=False,sort_algo=rectpack.SORT_SSIDE)
        pk.add_bin(SIZE,SIZE)
        for i,q in enumerate(isl): pk.add_rect(math.ceil(max(2,q[2]*s))+3,math.ceil(max(2,q[3]*s))+3,i)
        pk.pack(); R_=pk.rect_list()
        if len(R_)<len(isl): return False
        if assign:
            for _,x,y,_w,_h,i in R_:
                q=isl[i]; sx=2/max(q[2],1e-6) if q[2]*s<2 else s; sy=2/max(q[3],1e-6) if q[3]*s<2 else s
                for li,(cx,cy) in zip(q[0].loop_indices,q[1]): uvl[li].uv=((x+1.5+cx*q[4]*sx)/SIZE,(y+1.5+cy*q[4]*sy)/SIZE)
        return True
    lo,hi=20,400
    for _ in range(9):
        mid=(lo+hi)/2
        if pack(mid): lo=mid
        else: hi=mid
    pack(lo,True); print(g,'faces',len(isl),'texels/m',round(lo))
    img=bpy.data.images.new(g,SIZE,SIZE,float_buffer=True)
    for m in me.materials:
        nt=m.node_tree; tn=nt.nodes.new('ShaderNodeTexImage'); tn.image=img; nt.nodes.active=tn
    out[g]=img
sc.render.bake.use_pass_direct=True
for g,J in groups.items():
    for m in J.data.materials:
        nt=m.node_tree
        for n in nt.nodes:
            if n.type=='TEX_IMAGE' and n.image==out[g]: nt.nodes.active=n
    bpy.ops.object.select_all(action='DESELECT'); J.select_set(True); bpy.context.view_layer.objects.active=J
    bpy.ops.object.bake(type='COMBINED',pass_filter={'DIRECT','INDIRECT','DIFFUSE','EMIT'},margin=2)
    a=np.empty(SIZE*SIZE*4,np.float32); out[g].pixels.foreach_get(a); a=a.reshape(SIZE,SIZE,4)[::-1,:,:3]
    np.save(f'{OUT}/{g}.npy',a); print('baked',g,flush=True)
with open(f'{OUT}/room.bin','wb') as f:
    f.write(struct.pack('<I',4))
    for g,J in groups.items():
        me=J.data; me.calc_loop_triangles(); uvl=me.uv_layers.active.data; d=[]
        for t in me.loop_triangles:
            for li in t.loops:
                v=me.vertices[me.loops[li].vertex_index].co; u=uvl[li].uv; d+=[v.x,v.z,-v.y,u[0],1-u[1]]
        f.write(struct.pack('<I',len(d)//5)); f.write(struct.pack(f'<{len(d)}f',*d)); print(g,'tris',len(d)//15)
