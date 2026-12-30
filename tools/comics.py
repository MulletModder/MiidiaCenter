# usage: comics.py PAGES_DIR OUT_DIR   (Pepper&Carrot by David Revoy, CC BY 4.0)
import sys,glob,io,zipfile,os
from PIL import Image
src,out=sys.argv[1:3]
def pages(e):
    r=[]
    for f in sorted(glob.glob(f'{src}/{e}P*.png')):
        a=Image.open(f).convert('RGBA'); im=Image.new('RGB',a.size,'white'); im.paste(a,mask=a.split()[3])
        if f.endswith('P00.png'): # episode art becomes a portrait cover
            w,h=im.size; c=Image.new('RGB',(720,1017),'#f3e9d2'); s=im.resize((int(w*1.42),int(h*1.42)),Image.LANCZOS); x=(s.width-720)//2; c.paste(s.crop((x,0,x+720,s.height)),(0,1017-s.height)); from PIL import ImageDraw,ImageFont; d=ImageDraw.Draw(c); d.rectangle([0,0,720,1017-s.height],fill='#27376b'); F=ImageFont.truetype(os.environ['FONTS']+'/Bangers-Regular.ttf',150); d.text((360,18),'PEPPER',font=F,fill='#ffd07a',anchor='ma'); d.text((360,150),'& CARROT',font=F,fill='#f3e9d2',anchor='ma'); im=c
        r.append((os.path.basename(f)[:-4]+'.jpg',im))
    return r
for e,t,kind in(('E06','Pepper & Carrot - The Potion Contest','cbz'),('E08',"Pepper & Carrot - Pepper's Birthday",'cbz'),('E11','Pepper & Carrot - Witches of Chaosah','folder')):
    if kind=='folder': os.makedirs(f'{out}/{t}',exist_ok=True)
    else: z=zipfile.ZipFile(f'{out}/{t}.cbz','w',zipfile.ZIP_STORED)
    for n,im in pages(e):
        b=io.BytesIO(); im.save(b,'JPEG',quality=82,optimize=True)
        if kind=='folder': open(f'{out}/{t}/{n}','wb').write(b.getvalue())
        else: z.writestr(n,b.getvalue())
    if kind!='folder': z.close()
