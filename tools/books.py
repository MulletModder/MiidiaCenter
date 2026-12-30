# Public domain example books in every supported kind of document. usage: books.py GUTENBERG_DIR OUT_DIR
import sys,re,zipfile,html,os
src,out=sys.argv[1:3]; os.makedirs(out,exist_ok=True)
def rd(n):
    t=open(f'{src}/{n}.txt',encoding='latin-1').read().replace('\r',''); m=re.match(r'\s*\[(.*?)\]\s*',t,re.S); return t[m.end():] if m else t
HD=re.compile(r'^\s*(chapter|volume|book|act|scene|part|letter)\b.{0,60}$',re.I)
def paras(t):
    for p in re.split(r'\n\s*\n',t):
        p=p.strip('\n'); 
        if p.strip(): yield p
def chapters(t):
    c=[]; cur=[]
    for p in paras(t):
        h=len(p)<90 and HD.match(p.strip().split('\n')[0]) is not None
        if h and len(cur)>3: c.append(cur); cur=[]
        cur.append((h,p))
    c.append(cur); return c
def body(ps,verse):
    o=[]
    for h,p in ps:
        if h: o.append('<h2>%s</h2>'%html.escape(' '.join(p.split())))
        elif verse: o.append('<p>'+'<br/>'.join(html.escape(l.strip()) for l in p.split('\n') if l.strip())+'</p>')
        else: o.append('<p>%s</p>'%html.escape(' '.join(p.split())).replace(' --',' \u2014').replace('--','\u2014'))
    return '\n'.join(o)
def epub(n,title,author,verse=False):
    ch=chapters(rd(n)); z=zipfile.ZipFile(f'{out}/{title}.epub','w',zipfile.ZIP_DEFLATED,compresslevel=9); z.writestr('mimetype','application/epub+zip',zipfile.ZIP_STORED)
    z.writestr('META-INF/container.xml','<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
    pg=[('title',f'<h1>{html.escape(title)}</h1><p>{author}</p>')]+[(f'c{i}',body(c,verse)) for i,c in enumerate(ch)]
    z.writestr('OEBPS/content.opf',f'<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="i"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="i">{n}</dc:identifier><dc:title>{html.escape(title)}</dc:title><dc:creator>{author}</dc:creator><dc:language>en</dc:language></metadata><manifest>'+''.join(f'<item id="{i}" href="{i}.xhtml" media-type="application/xhtml+xml"/>' for i,_ in pg)+'</manifest><spine>'+''.join(f'<itemref idref="{i}"/>' for i,_ in pg)+'</spine></package>')
    for i,b in pg: z.writestr(f'OEBPS/{i}.xhtml',f'<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml"><head><title>{html.escape(title)}</title></head><body>{b}</body></html>')
    z.close()
for a in(('carroll-alice','Alice in Wonderland','Lewis Carroll'),('austen-emma','Emma','Jane Austen'),('austen-persuasion','Persuasion','Jane Austen'),('austen-sense','Sense and Sensibility','Jane Austen'),('melville-moby_dick','Moby Dick','Herman Melville'),('chesterton-thursday','The Man Who Was Thursday','G. K. Chesterton'),('chesterton-brown','Father Brown Stories','G. K. Chesterton'),('chesterton-ball','The Ball and the Cross','G. K. Chesterton'),('milton-paradise','Paradise Lost','John Milton',True),('whitman-leaves','Leaves of Grass','Walt Whitman',True),('bryant-stories','Stories to Tell Children','Sara Cone Bryant')): epub(*a)
open(f'{out}/Buster Bear.txt','w',encoding='utf-8').write('The Adventures of Buster Bear\nThornton W. Burgess\n\n'+rd('burgess-busterbrown'))
import docx
for n,t in(('shakespeare-macbeth','Macbeth'),('shakespeare-caesar','Julius Caesar')):
    d=docx.Document(); d.add_heading(t,0); d.add_paragraph('William Shakespeare')
    for p in paras(rd(n)):
        if HD.match(p.strip()) or re.match(r'^(Actus|Scena|Scoena)\b',p.strip()) and len(p)<80: d.add_heading(' '.join(p.split()),1); continue
        q=d.add_paragraph()
        for i,l in enumerate(p.split('\n')):
            if i: q.add_run().add_break()
            q.add_run(l.strip())
    d.save(f'{out}/{t}.docx')
open(f'{out}/Hamlet.html','w',encoding='utf-8').write('<!doctype html><meta charset=utf-8><title>Hamlet</title><h1>Hamlet</h1><p>William Shakespeare</p>'+body([(bool(re.match(r'^\s*(Actus|Scena|Scoena)\b',p)) and len(p)<80,p) for p in paras(rd('shakespeare-hamlet'))],True))
from fpdf import FPDF
pdf=FPDF(format=(105,148)); pdf.set_margins(12,14); pdf.set_auto_page_break(True,14); fd=os.environ['FONTS']; pdf.add_font('L','',f'{fd}/ComicNeue-Regular.ttf'); 
pdf.add_page(); pdf.set_fill_color(31,90,92); pdf.rect(0,0,105,148,'F'); pdf.set_text_color(243,233,210); pdf.set_font('Times','B',22); pdf.set_y(48); pdf.multi_cell(0,10,'Songs of\nInnocence and\nof Experience',align='C'); pdf.set_font('Times','I',13); pdf.ln(8); pdf.cell(0,8,'William Blake',align='C'); pdf.set_draw_color(224,164,46); pdf.set_line_width(.8); pdf.rect(7,7,91,134)
pdf.set_text_color(40,30,24); t=rd('blake-poems').split('THE BOOK of THEL\n',1)[-1]; poems=[]; cur=None
for p in paras(t):
    s=p.strip()
    if s.upper()==s and len(s)<60 and '\n' not in s: cur=[s,[]]; poems.append(cur)
    elif cur: cur[1].append(p)
for ti,ps in poems:
    if not ps: continue
    pdf.add_page(); pdf.set_font('Times','B',14); pdf.multi_cell(0,7,ti.title(),align='C'); pdf.ln(3); pdf.set_font('Times','',11.5)
    for p in ps: pdf.multi_cell(0,5.2,'\n'.join(l.strip() for l in p.split('\n')).encode('latin-1','replace').decode('latin-1')); pdf.ln(3)
pdf.output(f'{out}/Blake Songs.pdf')
open(f'{out}/A Quick Tour.md','w',encoding='utf-8').write('''# Welcome to Mii-dia Center

This little book is a **Markdown** file. The shelf also holds EPUB, Word, PDF, web page and plain text books, so you can see how each kind looks.

# Turning pages

Tap the right or left side of the page, swipe, or use the Control Pad. Tap the middle for the text size, a page slider and *Mark read*.

# Comics, panel by panel

Tap a panel and it fills both screens. Tap the right or left side, or press right or left, for the next one. The plus button goes closer still. Tap the middle to see the whole page again.

# Around the room

- **L** and **R** turn the room to the shelf, the TV, the record player and the arcade corner.
- **Y** lets the room revolve by itself.
- **X** steps closer. On the TV it also fills the screen.
- The Circle Pad looks around.

# Two screens at once

Start a video, then tap *Read* or *Play* below. The film keeps going on top while you read a comic or play Bookworm. Music does the same, and it keeps playing with the lid closed.

# Movies, channels, shuffle and subtitles

The *TV* tab has videos, movies and channels. A channel is a playlist: tap the plus next to a film or a song to put it in one. The crossed arrows shuffle songs, videos or a whole channel: everything plays once before anything comes again.

Subtitles can be written for you. Send a video over Wi-Fi from a PC with *Write subtitles* ticked, and the PC listens to it and adds them. If you have a .srt file already, give it the same name as the video. The CC button switches them.

# Adding your own

On the Shelf tab, tap *Add*. You can send files from a phone or PC over Wi-Fi, or copy them to the SD card under 3ds/MiidiaCenter. The gear button has a switch that hides everything that came with the app, this book too.

# Counting

The *Count* tab keeps a tally of the books and comics you own at home. Tap plus or minus, or hold to go faster. The chalkboard in the room shows the same numbers. Anything you finish reading here is counted separately.
''')
print(sorted((f,os.path.getsize(f'{out}/{f}')//1024) for f in os.listdir(out)))
