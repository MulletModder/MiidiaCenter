# usage: build.py OUT_DIR SINGLE.html  - the online page as a folder for a web host, and as one file to open from disk
import sys,os,base64,shutil
h=os.path.dirname(os.path.abspath(__file__)); out,one=sys.argv[1:3]; os.makedirs(out,exist_ok=True)
for f in('index.html','tv.webp','shrink.js','x264/x264.wasm'): shutil.copy(f'{h}/{f}',out)
shutil.copy(f'{h}/../romfs/web/subs.js',out); open(f'{out}/.nojekyll','w').close()
s=open(f'{h}/index.html',encoding='utf-8').read(); js=open(f'{h}/../romfs/web/subs.js',encoding='utf-8').read().replace('</script','<\\/script')
s=s.replace('<script src="subs.js"></script>','<script>'+js+'</script>').replace('<script src="shrink.js"></script>','<script>self.X264="data:application/wasm;base64,'+base64.b64encode(open(f'{h}/x264/x264.wasm','rb').read()).decode()+'"</script><script>'+open(f'{h}/shrink.js',encoding='utf-8').read()+'</script>').replace('src="tv.webp"','src="data:image/webp;base64,'+base64.b64encode(open(f'{h}/tv.webp','rb').read()).decode()+'"')
open(one,'w',encoding='utf-8').write(s)
