/* Makes a video small enough for the 3DS, inside this browser. The browser reads the film (WebCodecs, through
 * the Mediabunny library) and x264, built to WebAssembly in the folder x264, writes it at a constant quality, on several cores.
 *   const {file,note}=await Shrink(file,{to:'new'|'old',onStatus,stopped})
 * The picture is fitted into the 3DS screen and written as simple H.264, which the 3DS can read with the least work. */
{
const NPM=n=>'https://registry.npmjs.org/'+n, V='1.66.8';
const LIBS={mb:[NPM(`mediabunny/-/mediabunny-${V}.tgz`),2457117,{'dist/bundles/mediabunny.min.mjs':'js'}],
  ac3:[NPM(`@mediabunny/ac3/-/ac3-${V}.tgz`),1849576,{'dist/bundles/mediabunny-ac3.min.mjs':'js'}],
  aac:[NPM(`@mediabunny/aac-encoder/-/aac-encoder-${V}.tgz`),1730988,{'dist/bundles/mediabunny-aac-encoder.min.mjs':'js'}]};
/* crf: x264's quality number, lower is better and larger. max: the most kilobits a second a busy scene may take. sound: bits a second */
const SIZES={new:{w:400,h:240,fps:30,crf:25,max:700,level:30,sound:80e3},old:{w:240,h:136,fps:15,crf:25,max:260,level:13,sound:64e3}};
const PIECE=90;
/* each worker encodes one piece of the film at a time: {open} then pictures (RGBA) then {end} */
const WORK=`let e=null,p=0,i=0,size=0;const q=[];let up=null;
const start=async m=>{const im={};for(const f of WebAssembly.Module.imports(m))(im[f.module]=im[f.module]||{})[f.name]=()=>0;e=(await WebAssembly.instantiate(m,im)).exports;if(e._initialize)e._initialize()};
const one=d=>{
  if(d.open){const o=d.open;i=0;size=o.w*o.h*4;p=e.open_enc(o.w,o.h,o.fps,o.crf,o.max,o.level,0);if(!p)throw Error('The video writer did not start.');return}
  if(d.rgba){new Uint8Array(e.memory.buffer,p,size).set(new Uint8Array(d.rgba));if(e.add(i++)<0)throw Error('The video writer stopped.');postMessage({used:1});return}
  const n=e.finish(),u=new Uint8Array(e.memory.buffer),t=new Int32Array(e.memory.buffer,e.tab_ptr(),n*2).slice(),a=e.out_ptr(),h=e.head_ptr(),data=u.slice(a,a+e.out_len()),head=u.slice(h,h+e.head_len());
  postMessage({done:d.end,tab:t,data,head},[data.buffer]);
};
onmessage=async({data:d})=>{try{if(d.module){up=start(d.module);await up;return}await up;one(d)}catch(x){postMessage({error:String(x&&x.message||x)})}};`;
let mod=null;
const x264=()=>mod=mod||(async()=>WebAssembly.compile(self.X264?await (await fetch(self.X264)).arrayBuffer():await fetch('x264.wasm').then(r=>{if(!r.ok) throw Error('The video writer did not download.');return r.arrayBuffer()})))().catch(e=>{mod=null;throw e});
/* pictures in, H.264 packets out in the right order */
async function writer(o,emit){
  const m=await x264(), url=URL.createObjectURL(new Blob([WORK],{type:'text/javascript'})), n=Math.max(1,Math.min(6,(navigator.hardwareConcurrency||4)-1));
  const free=[], all=[], ready=new Map(), times=new Map();let wait=null,flying=0,cur=null,piece=0,count=0,next=0,bad=null,chain=Promise.resolve();
  const wake=()=>{if(wait){const w=wait;wait=null;w()}}, pause=()=>new Promise(r=>wait=r);
  for(let k=0;k<n;k++){
    const w=new Worker(url);all.push(w);free.push(w);w.postMessage({module:m});
    w.onerror=e=>{bad=bad||Error(e.message||'The video writer stopped.');wake()};
    w.onmessage=({data:d})=>{
      if(d.error) bad=bad||Error(d.error);
      else if(d.used) flying--;
      else{ free.push(w); ready.set(d.done,d);
        while(ready.has(next)){const r=ready.get(next),t=times.get(next);ready.delete(next);times.delete(next++);chain=chain.then(()=>emit(r,t)).catch(e=>{bad=bad||e;wake()})} }
      wake();
    };
  }
  const end=()=>{cur.postMessage({end:piece++});cur=null;count=0}, chk=()=>{if(bad) throw bad};
  return {
    async add(rgba,t){
      chk(); while(flying>=PIECE*4||(!cur&&!free.length)){await pause();chk()}
      if(!cur){cur=free.shift();times.set(piece,[]);cur.postMessage({open:o})}
      flying++;times.get(piece).push(t);cur.postMessage({rgba},[rgba]);
      if(++count===PIECE) end();
    },
    async finish(){ if(cur) end(); while(next<piece){chk();await pause()} await chain; chk(); },
    stop(){all.forEach(w=>w.terminate());URL.revokeObjectURL(url)}
  };
}
/* the "avcC" block an MP4 needs, from the two headers x264 gives */
function avcc(head){
  const v=new DataView(head.buffer,head.byteOffset), a=v.getUint32(0), sps=head.subarray(4,4+a), pps=head.subarray(8+a);
  const d=new Uint8Array([1,sps[1],sps[2],sps[3],255,225,a>>8,a&255,...sps,1,pps.length>>8,pps.length&255,...pps]);
  return {codec:'avc1.'+[...sps.subarray(1,4)].map(b=>b.toString(16).padStart(2,'0')).join(''),description:d};
}
let lib=null;
const open=async tell=>{
  if(lib) return lib;
  const get=async(n,t)=>new TextDecoder().decode((await NpmFiles(n+'-'+V,[LIBS[n]],t||(()=>{}))).js), url=t=>URL.createObjectURL(new Blob([t],{type:'text/javascript'}));
  const core=url(await get('mb',tell)), M=await import(core), more=async n=>import(url((await get(n)).replace(/from *"mediabunny"/g,'from"'+core+'"')));
  return lib={M,more};
};
/* collects the finished file in pieces, so that a long film does not need one huge block of memory */
function collector(){
  const parts=[];let head=null,end=0;
  return {stream:new WritableStream({write({data,position}){
      if(!head){head=data.slice();end=head.length;if(position) throw Error('unexpected start');return}
      if(position+data.length<=head.length){head.set(data,position);return}   /* the size at the front, filled in last */
      if(position!==end) throw Error('unexpected order');
      parts.push(new Blob([data]));end+=data.length;}}),
    file:name=>new File([head,...parts],name,{type:'video/mp4'})};
}
self.Shrink=async(file,{to='new',onStatus=()=>{},stopped=()=>false})=>{
  if(!self.VideoDecoder) throw Error('This browser cannot shrink videos. Chrome or Edge can.');
  const S=SIZES[to], {M,more}=await open((a,b)=>onStatus({step:'load',done:a,total:b}));
  const input=new M.Input({source:new M.BlobSource(file),formats:M.ALL_FORMATS});
  let out=null, pen=null;
  const quit=()=>{if(stopped()) throw Error('Stopped.');};
  try{
    if(!await input.canRead()) throw Error('This video file could not be read.');
    const V=await input.getPrimaryVideoTrack(), A=await input.getPrimaryAudioTrack();
    if(!V) throw Error('There is no picture in this file.');
    const dw=await V.getDisplayWidth(), dh=await V.getDisplayHeight(), vc=await V.getCodec(), ac=A&&await A.getCodec();
    const len=await V.computeDuration(), start=Math.min(await V.getFirstTimestamp(),A?await A.getFirstTimestamp():1e9);
    const st=await V.computePacketStats(200), fps=st.averagePacketRate||30, ch=A?await A.getNumberOfChannels():0, ab=A?(await A.computePacketStats(200)).averageBitrate||0:0;
    const mp4=/\.(mp4|m4v|mov|3gp)$/i.test(file.name), fits=dw<=S.w&&dh<=S.h&&fps<=S.fps*1.05;
    if(mp4&&fits&&vc==='avc'&&(!A||ac==='aac'||ac==='mp3')&&file.size*8/Math.max(1,len)<(to==='old'?170e3:230e3)) return {file,note:'It is already the right size.'};
    if(!await V.canDecode()) throw Error('This browser cannot read the picture ('+(vc||'unknown format')+').');
    const k=Math.min(1,S.w/dw,S.h/dh), w=Math.max(16,Math.round(dw*k/8)*8), h=Math.max(16,Math.round(dh*k/8)*8);
    const vs=new M.EncodedVideoPacketSource('avc');
    const box=collector();
    out=new M.Output({format:new M.Mp4OutputFormat({fastStart:false}),target:new M.StreamTarget(box.stream,{chunked:true,chunkSize:4<<20})});
    const step=Math.max(1/fps,1/S.fps);
    out.addVideoTrack(vs);
    /* sound: AAC in stereo that is small already is kept as it is, anything else becomes small AAC in stereo */
    let as=null,copy=false;
    if(A){
      copy=ac==='aac'&&ch<=2&&ab<S.sound*1.3;
      if(!copy){
        if(ac==='ac3'||ac==='eac3') (await more('ac3')).registerAc3Decoder();
        if(!await A.canDecode()) throw Error('This browser cannot read the sound ('+(ac||'unknown format')+').');
        const c={numberOfChannels:Math.min(2,ch),sampleRate:await A.getSampleRate(),bitrate:S.sound};
        if(!await M.canEncodeAudio('aac',c)) (await more('aac')).registerAacEncoder();
        as=new M.AudioSampleSource({codec:'aac',bitrate:S.sound});
      }else as=new M.EncodedAudioPacketSource('aac');
      out.addAudioTrack(as);
    }
    await out.start();
    let first=true;
    pen=await writer({w,h,fps:Math.round(1000/step),crf:S.crf,max:S.max,level:S.level},async(r,times)=>{
      const c=first&&{decoderConfig:{...avcc(r.head),codedWidth:w,codedHeight:h}};let at=0;
      for(let i=0;i<times.length;i++){
        const n=r.tab[i*2]; await vs.add(new M.EncodedPacket(r.data.subarray(at,at+n),r.tab[i*2+1]?'key':'delta',times[i],step),first?c:undefined); at+=n; first=false;
      }
    });
    const cv=document.createElement('canvas'); cv.width=w; cv.height=h; const g=cv.getContext('2d',{alpha:false,willReadFrequently:true}); g.imageSmoothingQuality='high';
    let failed=null, told=0; const ok=()=>{quit(); if(failed) throw failed;};
    const picture=async()=>{
      let next=-1e9;
      for await(const s of new M.VideoSampleSink(V).samples()){
        try{
          ok(); const t=s.timestamp-start;
          if(t<next-.25*step) continue;            /* thin out to the frame rate the 3DS manages */
          next=(t-next>step?t:next)+step;
          s.draw(g,0,0,w,h);
          await pen.add(g.getImageData(0,0,w,h).data.buffer,Math.max(0,t));
          if(performance.now()-told>250){ told=performance.now(); onStatus({step:'shrink',at:t,len:len-start,picture:cv}); await new Promise(r=>setTimeout(r,0)); }
        }finally{ s.close(); }
      }
      await pen.finish(); vs.close();
    };
    const noise=async()=>{
      if(!A) return;
      if(copy){
        const cfg=await A.getDecoderConfig(); let first=true;
        for await(const p of new M.EncodedPacketSink(A).packets()){ ok(); const t=p.timestamp-start; if(t<0) continue; await as.add(p.clone({timestamp:t}),first?{decoderConfig:cfg}:undefined); first=false; }
      }else for await(const s of new M.AudioSampleSink(A).samples()){
        try{
          ok(); const n=s.numberOfFrames, C=s.numberOfChannels, O=Math.min(2,C), d=new Float32Array(n*O), x=new Float32Array(n);
          for(let c=0;c<C;c++){
            s.copyTo(x,{planeIndex:c,format:'f32-planar'});
            for(let o=0;o<O;o++){                  /* film sound: the middle speaker carries the speech */
              const m=C<=2?(c===o?1:0):c===o?.6:c===2?.6:C>=6&&c>=4&&(c&1)===o?.3:0;
              if(m) for(let i=0,b=o*n;i<n;i++) d[b+i]+=x[i]*m;
            }
          }
          if(C>2) for(let i=0;i<d.length;i++) d[i]=Math.max(-1,Math.min(1,d[i]));
          const f=new M.AudioSample({data:d,format:'f32-planar',numberOfChannels:O,sampleRate:s.sampleRate,timestamp:Math.max(0,s.timestamp-start)});
          await as.add(f); f.close();
        }finally{ s.close(); }
      }
      as.close();
    };
    const both=await Promise.allSettled([picture(),noise()].map(p=>p.catch(e=>{failed=failed||e;throw e})));
    if(both.some(b=>b.status==='rejected')) throw failed;
    await out.finalize(); out=null;
    const res=box.file(file.name.replace(/\.[^.]*$/,'')+'.mp4');
    if(mp4&&fits&&vc==='avc'&&res.size>=file.size*.9) return {file,note:'It is already small.'};
    return {file:res,note:''};
  }finally{ if(pen) pen.stop(); if(out) try{await out.cancel()}catch(e){} input.dispose(); }
};
}
