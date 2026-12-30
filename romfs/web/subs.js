/* Writes subtitles for a video from its sound, all inside this browser.
 * Nothing is sent anywhere: the video is read from disk in small pieces, the
 * sound is decoded by the browser and OpenAI's Whisper (base, 8 bit) turns it
 * into text. Used by the page the 3DS serves and by the online page.
 *
 *   const text=await MakeSubs(file,{lang,english,load,onStatus,stopped})
 */
{
const RATE=16000;
const u32=(d,o)=>d.getUint32(o), str4=(d,o)=>String.fromCharCode(d.getUint8(o),d.getUint8(o+1),d.getUint8(o+2),d.getUint8(o+3));
const slice=async(f,a,n)=>new DataView(await f.slice(a,a+n).arrayBuffer());

/* boxes inside a DataView: [type,start,end] of each body */
function* boxes(d,a,b){
  while(a+8<=b){
    let n=u32(d,a),h=8;
    if(n===1){ if(a+16>b) return; n=u32(d,a+8)*4294967296+u32(d,a+12); h=16; }
    else if(n===0) n=b-a;
    if(n<h) return;
    yield [str4(d,a+4),a+h,Math.min(b,a+n)];
    a+=n;
  }
}
function box(d,a,b,path){
  for(const p of path.split('.')){
    let hit=null;
    for(const x of boxes(d,a,b)) if(x[0]===p){hit=x;break;}
    if(!hit) return null;
    a=hit[1]; b=hit[2];
  }
  return [a,b];
}
async function findMoov(f){
  let at=0;
  for(let k=0;k<4096&&at+8<=f.size;k++){
    const d=await slice(f,at,16);
    let n=u32(d,0); const t=str4(d,4);
    if(n===1&&d.byteLength>=16) n=u32(d,8)*4294967296+u32(d,12);
    else if(n===0) n=f.size-at;
    if(k===0&&!/^(ftyp|moov|mdat|free|skip|wide|pnot)$/.test(t)) return null;
    if(t==='moov') return n<200e6?slice(f,at,n):null;
    if(n<8) return null;
    at+=n;
  }
  return null;
}
/* AudioSpecificConfig -> what an ADTS header needs */
function asc(d,a,b){
  let bit=a*8; const get=n=>{let v=0;while(n--){const B=bit>>3; v=v*2+(B<b?(d.getUint8(B)>>(7-(bit&7)))&1:0); bit++;}return v;};
  const type=()=>{const t=get(5);return t===31?32+get(6):t;};
  const freq=()=>{const i=get(4);return i===15?{i:-1,hz:get(24)}:{i,hz:0};};
  let t=type(),f=freq(); const ch=get(4);
  if(t===5||t===29){ freq(); t=type(); }
  if(f.i<0){ const R=[96000,88200,64000,48000,44100,32000,24000,22050,16000,12000,11025,8000,7350]; f.i=R.reduce((m,r,i)=>Math.abs(r-f.hz)<Math.abs(R[m]-f.hz)?i:m,0); }
  return {type:t,freq:f.i,ch};
}
function esds(d,a,b){
  a+=4;
  const len=()=>{let n=0,c;do{c=d.getUint8(a++);n=n*128+(c&127);}while(c&128&&a<b);return n;};
  while(a<b){
    const tag=d.getUint8(a++); const n=len();
    if(tag===3){ const fl=d.getUint8(a+2); a+=3; if(fl&128)a+=2; if(fl&64)a+=1+d.getUint8(a); if(fl&32)a+=2; }
    else if(tag===4){ if(d.getUint8(a)!==0x40) return {oti:d.getUint8(a)}; a+=13; }
    else if(tag===5) return asc(d,a,a+n);
    else a+=n;
  }
  return null;
}
function soundTrack(d){
  let first=null;
  for(const m of boxes(d,0,d.byteLength)) if(m[0]==='moov') for(const t of boxes(d,m[1],m[2])) if(t[0]==='trak'){
    const h=box(d,t[1],t[2],'mdia.hdlr'); if(!h||str4(d,h[0]+8)!=='soun') continue;
    const md=box(d,t[1],t[2],'mdia.mdhd'), st=box(d,t[1],t[2],'mdia.minf.stbl'); if(!md||!st) continue;
    const scale=u32(d,md[0]+(d.getUint8(md[0])===1?20:12));
    const get=n=>box(d,st[0],st[1],n);
    const sd=get('stsd'),sz=get('stsz'),sc=get('stsc'),tt=get('stts'),co=get('stco'),c64=get('co64');
    if(!sd||!sz||!sc||!tt||!(co||c64)) continue;
    const e=sd[0]+8, fmt=str4(d,e+4), end=e+u32(d,e);
    let cfg=null;
    if(fmt==='mp4a'){
      const ver=d.getUint16(e+16); let q=e+36+(ver===1?16:ver===2?36:0);
      const es=box(d,q,end,'esds')||box(d,q,end,'wave.esds');
      if(es) cfg=esds(d,es[0],es[1]);
    }
    const n=u32(d,sz[0]+8), same=u32(d,sz[0]+4);
    if(!n) continue;
    const size=i=>same||u32(d,sz[0]+12+i*4);
    /* where each sample lies */
    const off=new Float64Array(n), nc=u32(d,(co||c64)[0]+4), ns=u32(d,sc[0]+4);
    let s=0,run=0;
    for(let c=0;c<nc&&s<n;c++){
      while(run+1<ns&&u32(d,sc[0]+8+(run+1)*12)<=c+1) run++;
      let per=u32(d,sc[0]+8+run*12+4), o=co?u32(d,co[0]+8+c*4):u32(d,c64[0]+8+c*8)*4294967296+u32(d,c64[0]+12+c*8);
      while(per--&&s<n){ off[s]=o; o+=size(s); s++; }
    }
    const when=new Float64Array(s+1); let i=0,T=0;
    for(let k=0,K=u32(d,tt[0]+4);k<K&&i<s;k++){ let c=u32(d,tt[0]+8+k*8); const dt=u32(d,tt[0]+12+k*8); while(c--&&i<s){ when[i++]=T/scale; T+=dt; } }
    while(i<s) when[i++]=T/scale;
    when[s]=T/scale;
    /* an edit list can start the sound later than the picture */
    let shift=0; const el=box(d,t[1],t[2],'edts.elst'), mv=box(d,m[1],m[2],'mvhd');
    if(el&&mv){
      const ms=u32(d,mv[0]+(d.getUint8(mv[0])===1?20:12)), v=d.getUint8(el[0]);
      for(let k=0,K=u32(d,el[0]+4),p=el[0]+8;k<K;k++,p+=v?20:12){
        const mt=v?d.getInt32(p+8)*4294967296+u32(d,p+12):d.getInt32(p+4);
        if(mt<0) shift+=(v?u32(d,p+4):u32(d,p))/ms; else { shift-=mt/scale; break; }
      }
    }
    const tr={fmt,cfg,n:s,size,off,when,shift};
    if(!first) first=tr;
  }
  return first;
}
let ctx=null;
async function decode(buf){
  ctx=ctx||new OfflineAudioContext(1,1,RATE);
  const a=await ctx.decodeAudioData(buf), n=a.length, out=new Float32Array(n), C=a.numberOfChannels;
  for(let c=0;c<C;c++){
    const w=C===6?[.25,.25,.6,0,.1,.1][c]:1/C, x=a.getChannelData(c);  /* film sound: speech is in the middle speaker */
    if(w) for(let i=0;i<n;i++) out[i]+=x[i]*w;
  }
  return out;
}
/* the sound in pieces of about a minute: yields {t,pcm,done} */
async function* sound(f){
  const mv=await findMoov(f), tr=mv&&soundTrack(mv);
  if(mv&&(tr||!box(mv,0,mv.byteLength,'moov.mvex'))){  /* mvex: a file in fragments, read whole below */
    if(!tr) throw Error('This video has no sound.');
    const c=tr.cfg, mp3=tr.fmt==='.mp3'||c&&(c.oti===0x6b||c.oti===0x69);
    if(!mp3&&(!c||c.oti||c.type<1||c.type>4)) throw Error('The sound in this video is in a format ('+tr.fmt.trim()+') that this page cannot read. MP4 with AAC sound works.');
    let i=0;
    while(i<tr.n){
      const a=i, t0=tr.when[i];
      while(i<tr.n&&tr.when[i]-t0<60) i++;
      let bytes=0; for(let k=a;k<i;k++) bytes+=tr.size(k)+(mp3?0:7);
      const out=new Uint8Array(bytes); let o=0,k=a;
      while(k<i){                                 /* read neighbours together */
        let e=k,hi=tr.off[k]+tr.size(k);
        while(e+1<i&&tr.off[e+1]>=hi&&tr.off[e+1]-hi<65536){ e++; hi=tr.off[e]+tr.size(e); }
        const base=tr.off[k], raw=new Uint8Array(await f.slice(base,hi).arrayBuffer());
        for(;k<=e;k++){
          const n=tr.size(k), s=raw.subarray(tr.off[k]-base,tr.off[k]-base+n);
          if(!mp3){ const L=n+7;
            out[o]=0xff; out[o+1]=0xf1; out[o+2]=(c.type-1)<<6|c.freq<<2|c.ch>>2; out[o+3]=(c.ch&3)<<6|L>>11;
            out[o+4]=L>>3&255; out[o+5]=(L&7)<<5|31; out[o+6]=0xfc; o+=7; }
          out.set(s,o); o+=n;
        }
      }
      let pcm; try{ pcm=await decode(out.buffer); }catch(e){ pcm=null; }
      const want=Math.round((tr.when[i]-t0)*RATE);
      if(!pcm){ if(a===0) throw Error('This browser cannot read the sound in this video. Try Chrome, Edge or Safari.'); pcm=new Float32Array(want); }
      if(pcm.length>want+RATE/4) pcm=pcm.subarray(0,want);
      else if(pcm.length<want){ const p=new Float32Array(want); p.set(pcm); pcm=p; }
      yield {t:t0+tr.shift,pcm,done:i/tr.n};
    }
    return;
  }
  if(f.size>400e6) throw Error('This file is too big to read here unless it is an MP4.');
  let pcm; try{ pcm=await decode(await f.arrayBuffer()); }catch(e){ throw Error('This browser cannot read the sound in this file. MP4 with AAC sound works.'); }
  for(let a=0;a<pcm.length;a+=60*RATE) yield {t:a/RATE,pcm:pcm.subarray(a,a+60*RATE),done:Math.min(1,(a+60*RATE)/pcm.length)};
}

/* ---- where people speak ---- */
const F=512, FR=F/RATE;                            /* one look of the speech finder: 32 ms */
/* turns the finder's scores into stretches of speech, a bit at a time */
function finder(){
  let on=-1,quiet=0,n=0,ps=[],top=0;
  const end=(e,out)=>{ if(e-on>=8&&top>.5) out.push([on,e]); top=0; on=-1; quiet=0; };
  return (p,last)=>{
    const out=[];
    for(const v of p){
      ps.push(v); if(v>top) top=v;
      if(on<0){ if(v>.4){on=n;top=v;quiet=0;ps=[v];} }
      else{
        if(v<.3) quiet++; else quiet=0;
        if(quiet>=12) end(n-quiet+1,out);
        else if(n-on>=25/FR){                      /* nobody pauses: cut at the least certain spot */
          let m=ps.length-1; for(let i=ps.length-1;i>ps.length-10/FR;i--) if(ps[i]<ps[m]) m=i;
          const c=on+m, rest=ps.slice(m); out.push([on,c]); on=c; ps=rest; quiet=0;
        }
      }
      n++;
    }
    if(last&&on>=0) end(n,out);
    return out;
  };
}
/* times inside a packed piece -> times in the film */
function place(c,segs){
  const lap=s=>Math.min(c.b,s.w+s.len)-Math.max(c.a,s.w);
  const hit=segs.filter(s=>lap(s)>.35); let i=hit[0],j=hit[hit.length-1];
  if(!i){ i=j=segs.reduce((m,s)=>lap(s)>lap(m)?s:m); }
  if(j.t-(i.t+i.len)>2.5) i=j=hit.reduce((m,s)=>lap(s)>lap(m)?s:m);
  const at=(t,s)=>s.t+Math.min(s.len,Math.max(0,t-s.w));
  return {a:at(c.a,i),b:at(c.b,j),text:c.text};
}

/* ---- text to tidy cues ---- */
const JUNK=/^(thanks? (you )?(so much )?for watching.*|please subscribe.*|(don't forget to )?(like and )?subscribe.*|subtitles? by.*|.*amara\.org.*|you|\.+|♪+)[.!\s]*$/i;
function wrap(s){
  if(s.length<=38) return s;
  let best=-1; for(let i=1;i<s.length-1;i++) if(s[i]===' '&&(best<0||Math.abs(i-s.length/2)<Math.abs(best-s.length/2))) best=i;
  return best<0?s:s.slice(0,best)+'\n'+s.slice(best+1);
}
function tidy(raw){
  const cues=[];
  for(let {a,b,text} of raw){
    text=text.replace(/\s+/g,' ').trim();
    if(!text||JUNK.test(text)||/^[\[(*♪][^\])]*[\])*♪]?$/.test(text)&&!/[\])] *\w/.test(text)) continue;
    const w=text.split(' ');                       /* the same few words over and over: a known slip on noise */
    if(w.length>=8&&new Set(w.map(x=>x.toLowerCase())).size<=w.length/5) continue;
    if(!(b>a+.3)) b=a+Math.max(1,text.length/16);
    const parts=[]; let cur='';
    const cjk=!text.includes(' ')&&text.length>40;
    for(const q of cjk?text.match(/.{1,24}/gu):w){
      if(cur&&(cur+' '+q).length>72){parts.push(cur);cur='';}
      cur=cur&&!cjk?cur+' '+q:cur+q;
      if(cur.length>34&&/[.!?…。！？]$/.test(q)){parts.push(cur);cur='';}
    }
    if(cur) parts.push(cur);
    const all=parts.reduce((n,p)=>n+p.length,0); let t=a;
    for(const p of parts){ const e=t+(b-a)*p.length/all; cues.push({a:t,b:e,text:p}); t=e; }
  }
  for(let i=0;i<cues.length;i++){                  /* long enough to read, never over the next one */
    const c=cues[i], nx=i+1<cues.length?cues[i+1].a:1e9, least=c.a+Math.min(5,Math.max(1,c.text.length/18));
    c.b=Math.min(Math.max(c.b,least),nx-.04); if(c.b<c.a+.2) c.b=c.a+.2;
    if(c.b>c.a+8) c.b=c.a+8;
  }
  return cues;
}
const stamp=t=>{const m=Math.max(0,Math.round(t*1000)),p=(v,n)=>String(v).padStart(n,'0');return p(Math.floor(m/3600000),2)+':'+p(Math.floor(m/60000)%60,2)+':'+p(Math.floor(m/1000)%60,2)+','+p(m%1000,3);};
const srt=cues=>cues.map((c,i)=>(i+1)+'\n'+stamp(c.a)+' --> '+stamp(c.b)+'\n'+wrap(c.text)+'\n').join('\n');

/* ---- the worker that listens ---- */
const WORK=`
let run=null,vad=null,st=null,tail=new Float32Array(0),ctx=new Float32Array(64),O=null,age=0,calm=0;const blank=()=>new O.Tensor('float32',new Float32Array(256),[2,1,128]);
onmessage=async e=>{const m=e.data;try{
 if(m.files){
  const F=m.files,url=(n,t)=>URL.createObjectURL(new Blob([F[n]],{type:t}));
  const ort=url('ort.mjs','text/javascript');
  let src=new TextDecoder().decode(F['transformers.js']);
  src=src.replace(/from *"onnxruntime-web\\/webgpu"/,'from"'+ort+'"').replace(/from *"onnxruntime-common"/g,'from"'+ort+'"');
  const T=await import(URL.createObjectURL(new Blob([src],{type:'text/javascript'})));
  const real=self.fetch.bind(self);
  const mine=async(u,o)=>{const s=String(u&&u.url||u),k=s.startsWith('https://model.invalid/')?s.slice(22).split('/').pop():null;
   if(k===null)return real(u,o);
   const b=F[k];return b?new Response(b,{status:200,headers:{'content-length':String(b.byteLength)}}):new Response('',{status:404});};
  self.fetch=mine;const E=T.env;E.fetch=mine;E.allowLocalModels=false;E.allowRemoteModels=true;E.useBrowserCache=false;E.useWasmCache=false;
  E.remoteHost='https://model.invalid/';E.remotePathTemplate='{model}/';
  const w=E.backends.onnx.wasm;w.numThreads=self.crossOriginIsolated?Math.min(4,navigator.hardwareConcurrency||1):1;w.proxy=false;
  w.wasmPaths={mjs:url('ort-wasm.mjs','text/javascript'),wasm:url('ort-wasm.wasm','application/wasm')};
  run=await T.pipeline('automatic-speech-recognition','whisper',{dtype:'q8',device:'wasm'});
  O=await import(ort);vad=await O.InferenceSession.create(F['vad.onnx'],{executionProviders:['wasm']});
  postMessage({ready:1});
 }else if(m.vad){
  if(m.fresh){st=blank();tail=new Float32Array(0);ctx=new Float32Array(64);}
  const x=new Float32Array(tail.length+m.vad.length);x.set(tail);x.set(m.vad,tail.length);const p=[];let i=0;if(m.fresh)age=calm=0;
  const sr=new O.Tensor('int64',BigInt64Array.from([16000n]),[]);
  for(;i+512<=x.length;i+=512){const z=new Float32Array(576);z.set(ctx);z.set(x.subarray(i,i+512),64);ctx=z.slice(512);
   const r=await vad.run({input:new O.Tensor('float32',z,[1,576]),state:st,sr});st=r.stateN;const v=r.output.data[0];p.push(v);
   age++;calm=v<.15?calm+1:0;if(age>125&&calm>12){st=blank();age=0;}}  /* it goes deaf after long music unless it starts afresh */
  tail=x.slice(i);postMessage({p});
 }else{
  const r=await run(m.pcm,{return_timestamps:true,language:m.lang,task:m.english?'translate':'transcribe',max_new_tokens:220});
  postMessage({out:(r.chunks||[]).map(c=>({a:c.timestamp[0],b:c.timestamp[1],text:c.text}))});
 }}catch(x){postMessage({err:String(x&&x.message||x)});}};`;
let worker=null;
const ask=(msg,move)=>new Promise((ok,no)=>{worker.onmessage=e=>e.data.err?no(Error(e.data.err)):ok(e.data);worker.onerror=e=>no(Error(e.message||'The subtitle engine did not start.'));worker.postMessage(msg,move||[]);});

self.MakeSubs=async(file,{lang='en',english=false,load,onStatus=()=>{},stopped=()=>false})=>{
  const quit=()=>{if(stopped()) throw Error('Stopped.');};
  const it=sound(file); let first=await it.next();   /* say at once if the sound cannot be read */
  if(!worker){
    const files=await load((a,b)=>onStatus({step:'load',done:a,total:b})); quit();
    onStatus({step:'start'});
    worker=new Worker(URL.createObjectURL(new Blob([WORK],{type:'text/javascript'})),{type:'module'});
    try{ await ask({files}); }catch(e){ worker.terminate(); worker=null; throw e; }
  }
  const raw=[], find=finder(), GAP=.6, PAD=.3; let keep=new Float32Array(0), k0=0, done=0, t0=null, pack=[], used=0, fresh=true;
  const hear=async()=>{                            /* listen to one packed piece (under 30 s) */
    if(!pack.length) return;
    const pcm=new Float32Array(Math.ceil(used*RATE)); for(const s of pack) pcm.set(s.pcm.subarray(0,pcm.length-Math.round(s.w*RATE)),Math.round(s.w*RATE));
    const segs=pack; pack=[]; used=0; quit();
    const r=await ask({pcm,lang,english},[pcm.buffer]);
    for(const c of r.out){ const a=c.a??0, e=c.b??1e9; if(c.text.trim()) raw.push(place({a,b:Math.max(e,a+.1),text:c.text},segs)); }
    onStatus({step:'listen',at:segs[segs.length-1].t,said:raw.length?raw[raw.length-1].text.trim():''});
  };
  for(let x=first;;x=await it.next()){
    const last=x.done; quit();
    if(!last){
      if(t0===null) t0=x.value.t;                  /* sample 0 of the film's sound */
      const j=new Float32Array(keep.length+x.value.pcm.length); j.set(keep); j.set(x.value.pcm,keep.length); keep=j;
    }
    const r=last?{p:[]}:await ask({vad:x.value.pcm,fresh}); fresh=false;
    for(const [a,b] of find(r.p,last)){
      const A=Math.max(k0,done,Math.round(a*F-PAD*RATE)), B=Math.min(k0+keep.length,Math.round(b*F+PAD*RATE)), len=(B-A)/RATE;
      if(used+GAP+len>28.5) await hear();
      const w=used?used+GAP:0; pack.push({w,len,t:t0+A/RATE,pcm:keep.slice(A-k0,B-k0)}); used=w+len; done=B;
    }
    if(last){ await hear(); break; }
    const drop=keep.length-40*RATE; if(drop>0){ keep=keep.slice(drop); k0+=drop; }
    onStatus({step:'read',done:x.value.done,at:x.value.t});
  }
  const cues=tidy(raw);
  if(!cues.length) throw Error('No speech was found in this video.');
  return srt(cues);
};

/* ---- getting the engine from npm's public registry (3DS page) ---- */
const NPM=[
 ['https://registry.npmjs.org/@huggingface/transformers/-/transformers-4.4.0.tgz',2630774,{'dist/transformers.web.min.js':'transformers.js'}],
 ['https://registry.npmjs.org/onnxruntime-web/-/onnxruntime-web-1.31.1.tgz',34586352,{'dist/ort.wasm.min.mjs':'ort.mjs','dist/ort-wasm-simd-threaded.mjs':'ort-wasm.mjs','dist/ort-wasm-simd-threaded.wasm':'ort-wasm.wasm'}],
 ['https://registry.npmjs.org/@ricky0123/vad-web/-/vad-web-0.0.31.tgz',5471324,{'dist/silero_vad_v6.onnx':'vad.onnx'}],
 ['https://registry.npmjs.org/sts-whisper-base/-/sts-whisper-base-1.0.0.tgz',52236560,null]];
const db=(mode,fn)=>new Promise(ok=>{try{const q=indexedDB.open('miidia-subs',1);q.onupgradeneeded=()=>q.result.createObjectStore('f');q.onerror=()=>ok(null);
  q.onsuccess=()=>{try{const t=q.result.transaction('f',mode),r=fn(t.objectStore('f'));t.oncomplete=()=>ok(r.result);t.onerror=t.onabort=()=>ok(null);}catch(e){ok(null);}};}catch(e){ok(null);}});
self.NpmFiles=async(key,NPM,tell)=>{
  const kept=await db('readonly',s=>s.get(key)); if(kept) return kept;
  const total=NPM.reduce((n,x)=>n+x[1],0), files={}; let got=0;
  for(const [url,,want] of NPM){
    const r=await fetch(url); if(!r.ok||!r.body) throw Error('Failed to fetch');
    const count=new TransformStream({transform(c,k){got+=c.byteLength;tell(Math.min(got,total),total);k.enqueue(c);}});
    const tar=new Uint8Array(await new Response(r.body.pipeThrough(count).pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
    const txt=(a,n)=>new TextDecoder().decode(tar.subarray(a,a+n)).split('\0')[0];
    for(let p=0;p+512<=tar.length&&tar[p];){
      const n=parseInt(txt(p+124,12).trim(),8)||0, pre=txt(p+345,155), name=((pre?pre+'/':'')+txt(p,100)).replace(/^package\//,'');
      const as=want?want[name]:/\.(json|txt|onnx)$/.test(name)&&name!=='package.json'?name.split('/').pop():null;
      if(as) files[as]=tar.slice(p+512,p+512+n);
      p+=512+Math.ceil(n/512)*512;
    }
  }
  await db('readwrite',s=>s.put(files,key));
  return files;
};
self.SubsFromNpm=tell=>NpmFiles('engine-3',NPM,tell);
}
