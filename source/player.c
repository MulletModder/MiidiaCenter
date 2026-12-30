// Video and music playback: FFmpeg demuxing and decoding, audio-led timing
#include "app.h"
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
struct Player pl;
#define NF 4
#define NP 512
typedef struct{AVPacket*p[NP];int r,w;}PQ;
static AVFormatContext*fc;static AVCodecContext*vc,*ac;static AVStream*vs,*as;static AVIOContext*io;static FILE*fp;static PQ vq,aq;static size_t qbytes;
static AVFrame*fq[NF],*tmp,*af;static _Atomic int fr,fw;static _Atomic bool eof,vdone,adone,abase_ok;static _Atomic float abase,skip_to,written;static double last_c,last_t,tstart;static s16*pcm;static _Atomic int pcm_n,pcm_p;static int pcm_cap;static Tex*vt[2];static int vti;static int out_rate;
static _Atomic s16 hist[32768];static _Atomic u32 hist_w;
static int cnt(PQ*q){return q->w-q->r;}static void pq_clear(PQ*q){while(q->r<q->w){av_packet_free(&q->p[q->r%NP]);q->r++;}q->r=q->w=0;}
static int rdcb(void*o,uint8_t*b,int n){int k=fread(b,1,n,fp);return k>0?k:AVERROR_EOF;}
static int64_t skcb(void*o,int64_t p,int wh){if(wh==AVSEEK_SIZE){long c=ftell(fp);fseek(fp,0,SEEK_END);long e=ftell(fp);fseek(fp,c,SEEK_SET);return e;}return fseek(fp,p,wh&~AVSEEK_FORCE)?-1:ftell(fp);}
static bool hold;static void go(void){snd_pause(pl.paused||hold);}
static void wind(float len,int dir,bool load){pl.fx=pl.fxlen=len;pl.fxdir=dir;pl.fxload=load;hold=true;} // the tape winds, and the film waits for it
static void drop(void){pq_clear(&vq);pq_clear(&aq);qbytes=0;for(int i=0;i<NF;i++)if(fq[i])av_frame_unref(fq[i]);fr=fw=0;pcm_n=pcm_p=0;eof=vdone=adone=false;abase_ok=false;written=0;}
static void shut(void){pl.open=false;subs_close();snd_close();drop();avcodec_free_context(&vc);avcodec_free_context(&ac);if(fc)avformat_close_input(&fc);if(io){av_freep(&io->buffer);avio_context_free(&io);}if(fp)fclose(fp);fp=NULL;vs=as=NULL;}
void player_close(void){plat_lock(0);if(pl.it&&pl.open){double p=player_pos();pl.it->pos=pl.ended||pl.it->kind==K_MUSIC?0:(int)p;}shut();plat_unlock(0);bool save_=pl.it!=NULL;for(int i=0;i<2;i++){tex_free(vt[i]);vt[i]=NULL;}memset(&pl,0,sizeof pl);if(save_)lib_save();}
static AVCodecContext*dec(AVStream*s){const AVCodec*c=avcodec_find_decoder(s->codecpar->codec_id);if(!c)return NULL;AVCodecContext*x=avcodec_alloc_context3(c);if(!x)return NULL;avcodec_parameters_to_context(x,s->codecpar);x->pkt_timebase=s->time_base;x->thread_count=1;
	if(s->codecpar->codec_type==AVMEDIA_TYPE_VIDEO){x->flags2|=AV_CODEC_FLAG2_FAST;x->skip_loop_filter=plat_is_new?AVDISCARD_NONREF:AVDISCARD_ALL;}if(avcodec_open2(x,c,NULL)<0){avcodec_free_context(&x);}return x;}
static void seek(double t);
bool player_open(Item*it){
	player_close();plat_lock(0);pl.it=it;av_log_set_level(AV_LOG_QUIET);if(!tmp){tmp=av_frame_alloc();af=av_frame_alloc();for(int i=0;i<NF;i++)fq[i]=av_frame_alloc();}
	#define DIE(...) {snprintf(pl.err,sizeof pl.err,__VA_ARGS__);shut();plat_unlock(0);pl.it=NULL;return false;}
	fp=fopen(plat_path(it->path),"rb");if(!fp)DIE("The file can't be read.")setvbuf(fp,NULL,_IOFBF,32768);io=avio_alloc_context(av_malloc(32768),32768,0,NULL,rdcb,NULL,skcb);fc=avformat_alloc_context();fc->pb=io;fc->probesize=1<<20;fc->max_analyze_duration=AV_TIME_BASE;
	if(avformat_open_input(&fc,NULL,NULL,NULL)<0)DIE("This file type can't be played.")
	bool need=false;for(u32 i=0;i<fc->nb_streams;i++){AVCodecParameters*c=fc->streams[i]->codecpar;if(c->codec_type==AVMEDIA_TYPE_AUDIO&&(!c->sample_rate||!c->ch_layout.nb_channels))need=true;}if(!fc->nb_streams||need||fc->duration<=0)avformat_find_stream_info(fc,NULL);
	const AVPacket*pic=NULL;
	for(u32 i=0;i<fc->nb_streams;i++){AVStream*s=fc->streams[i];s->discard=AVDISCARD_ALL;if(s->disposition&AV_DISPOSITION_ATTACHED_PIC){pic=&s->attached_pic;continue;}if(s->codecpar->codec_type==AVMEDIA_TYPE_VIDEO&&!vs&&IS_VID(it->kind))vs=s;if(s->codecpar->codec_type==AVMEDIA_TYPE_AUDIO&&!as)as=s;}
	if(IS_VID(it->kind)&&!vs)DIE("There is no video in this file.")
	if(vs){int w=vs->codecpar->width,h=vs->codecpar->height;const char*nm=avcodec_get_name(vs->codecpar->codec_id);if(w>1024||h>1024)DIE("%dx%d is too big for the 3DS. Convert it to 400x240.",w,h)vc=dec(vs);if(!vc)DIE("%s video isn't supported. Use H.264.",nm)if(vc->pix_fmt!=AV_PIX_FMT_NONE&&vc->pix_fmt!=AV_PIX_FMT_YUV420P&&vc->pix_fmt!=AV_PIX_FMT_YUVJ420P)DIE("10-bit video isn't supported. Use 8-bit H.264.")
		pl.vw=w&~15;pl.vh=h&~7;int tw=8,th=8;while(tw<w)tw*=2;while(th<h)th*=2;for(int i=0;i<2;i++)if(!(vt[i]=tex_new(tw,th,TEX_565)))DIE("Not enough memory for this video.")vs->discard=AVDISCARD_DEFAULT;pl.video=true;}
	if(as){ac=dec(as);if(ac){as->discard=AVDISCARD_DEFAULT;}else as=NULL;}
	if(!vs&&!as)DIE("This sound format isn't supported.")
	out_rate=as?ac->sample_rate:0;if(out_rate<4000||out_rate>192000)out_rate=as?44100:0;
	pl.audio=as&&snd_ok;if(as&&!snd_ok){if(!vs)DIE("No sound: run the DSP1 app once, then restart.")avcodec_free_context(&ac);as->discard=AVDISCARD_ALL;as=NULL;}
	pl.dur=fc->duration>0?fc->duration/(double)AV_TIME_BASE:0;it->total=(int)pl.dur;tstart=fc->start_time!=AV_NOPTS_VALUE?fc->start_time/(double)AV_TIME_BASE:0;
	AVDictionaryEntry*e=av_dict_get(fc->metadata,"title",NULL,0);snprintf(pl.name,sizeof pl.name,"%.63s",e?e->value:it->title);e=av_dict_get(fc->metadata,"artist",NULL,0);snprintf(pl.artist,sizeof pl.artist,"%.63s",e?e->value:"");
	if(vs){subs_open(it->path);for(u32 i=0;i<fc->nb_streams;i++){AVStream*s=fc->streams[i];if(s->codecpar->codec_type==AVMEDIA_TYPE_SUBTITLE&&(s->codecpar->codec_id==AV_CODEC_ID_MOV_TEXT||s->codecpar->codec_id==AV_CODEC_ID_TEXT)){AVDictionaryEntry*e=av_dict_get(s->metadata,"language",NULL,0);s->discard=AVDISCARD_DEFAULT;subs_track(i,e?e->value:NULL);}}}
	if(it->kind==K_MUSIC)art_set(pic?pic->data:NULL,pic?pic->size:0);
	if(as)snd_open(out_rate);snd_volume(save.vol/100.f);last_c=0;last_t=plat_time();skip_to=0;pl.err[0]=0;memset((void*)hist,0,sizeof hist);hist_w=0;hold=false;if(vs)wind(1.5f,1,true);go();pl.open=true;double res=it->pos;plat_unlock(0);
	if(res>5&&res<pl.dur-10)seek(res);return true;}
void player_pause(bool p){if(!pl.open)return;if(!p&&pl.ended){pl.ended=false;player_seek(0);}double c=player_pos();plat_lock(0);last_c=c;last_t=plat_time();pl.paused=p;go();plat_unlock(0);}
double player_pos(void){if(!pl.open)return 0;double c;
	if(as&&!(adone&&snd_played()>=written-.02)){c=abase_ok?abase+snd_played():skip_to;last_c=c;last_t=plat_time();}
	else if(pl.paused||hold||pl.ended||(!as&&!pl.frame&&fr==fw)){c=last_c;last_t=plat_time();}else{double n=plat_time();last_c+=n-last_t;last_t=n;c=last_c;}
	return c<0?0:pl.dur>0&&c>pl.dur?pl.dur:c;}
void player_seek(double t){if(!pl.open)return;if(pl.video&&!pl.fxload)wind(.55f,t<player_pos()?-1:1,false);seek(t);}
static void seek(double t){if(!pl.open)return;t=CLAMP(t,0,pl.dur>1?pl.dur-1:0);plat_lock(0);int64_t ts=(t+tstart)*AV_TIME_BASE;if(av_seek_frame(fc,-1,ts,AVSEEK_FLAG_BACKWARD)>=0||av_seek_frame(fc,-1,ts,0)>=0){if(vc)avcodec_flush_buffers(vc);if(ac)avcodec_flush_buffers(ac);drop();snd_flush();pl.frame=false;skip_to=t;last_c=t;last_t=plat_time();pl.ended=false;}go();plat_unlock(0);}
static float samp(AVFrame*f,int ch,int i){int pl_=av_sample_fmt_is_planar(f->format),n=f->ch_layout.nb_channels;const u8*d=f->extended_data[pl_?ch:0];int k=pl_?i:i*n+ch;switch(av_get_packed_sample_fmt(f->format)){case AV_SAMPLE_FMT_S16:return((s16*)d)[k];case AV_SAMPLE_FMT_FLT:return((float*)d)[k]*32767;case AV_SAMPLE_FMT_S32:return((int32_t*)d)[k]/65536.f;case AV_SAMPLE_FMT_U8:return(d[k]-128)*256;case AV_SAMPLE_FMT_DBL:return((double*)d)[k]*32767;default:return 0;}}
static void take_audio(void){ // af -> pcm
	int n=af->nb_samples,c=af->ch_layout.nb_channels;if(n>pcm_cap){pcm=realloc(pcm,n*4);pcm_cap=n;}double t=af->best_effort_timestamp==AV_NOPTS_VALUE?(abase_ok?abase+written:skip_to):af->best_effort_timestamp*av_q2d(as->time_base)-tstart;int from=0;
	if(!abase_ok){if(t+n/(double)out_rate<=skip_to)return;if(t<skip_to){from=(skip_to-t)*out_rate;if(from>=n)return;t=skip_to;}abase=t;abase_ok=true;}
	if(c==2&&af->format==AV_SAMPLE_FMT_FLTP){const float*l=(float*)af->data[0],*r=(float*)af->data[1];for(int i=0;i<n;i++){int a=l[i]*32767,b=r[i]*32767;pcm[i*2]=CLAMP(a,-32768,32767);pcm[i*2+1]=CLAMP(b,-32768,32767);}}
	else if(c==2&&af->format==AV_SAMPLE_FMT_S16P){const s16*l=(s16*)af->data[0],*r=(s16*)af->data[1];for(int i=0;i<n;i++){pcm[i*2]=l[i];pcm[i*2+1]=r[i];}}
	else for(int i=0;i<n;i++){float a=samp(af,0,i),b=c>1?samp(af,1,i):a;if(c>2){float m=samp(af,2,i)*.7f;a=a*.7f+m;b=b*.7f+m;}pcm[i*2]=CLAMP(a,-32768,32767);pcm[i*2+1]=CLAMP(b,-32768,32767);}
	pcm_p=from;pcm_n=n;}
static _Atomic float shown_c;static double rawclock(void){return as?(abase_ok?abase+snd_played():skip_to):shown_c;}
bool player_step(void){
	bool did=false;plat_lock(0);if(!pl.open||pl.ended){plat_unlock(0);return false;}
	// 1. sound first
	if(as){ if(pcm_p<pcm_n){int k=snd_space();if(k>0){if(k>pcm_n-pcm_p)k=pcm_n-pcm_p;snd_write(pcm+pcm_p*2,k);for(int i=0;i<k;i+=2)hist[(hist_w++)&32767]=(pcm[(pcm_p+i)*2]+pcm[(pcm_p+i)*2+1])/2;pcm_p+=k;written=written+k/(float)out_rate;did=true;}}
		if(!did&&pcm_p>=pcm_n&&!adone){int r=avcodec_receive_frame(ac,af);if(r>=0){take_audio();av_frame_unref(af);did=true;}else if(r==AVERROR_EOF)adone=true;else if(cnt(&aq)){AVPacket*p=aq.p[aq.r%NP];aq.r++;qbytes-=p->size;avcodec_send_packet(ac,p);av_packet_free(&p);did=true;}else if(eof){avcodec_send_packet(ac,NULL);did=true;}} }
	// 2. pictures
	if(!did&&vs&&!vdone&&fw-fr<NF){int r=avcodec_receive_frame(vc,tmp);if(r>=0){double t=tmp->best_effort_timestamp==AV_NOPTS_VALUE?rawclock():tmp->best_effort_timestamp*av_q2d(vs->time_base)-tstart;double lag=rawclock()-t;
			vc->skip_frame=lag>1.2?AVDISCARD_NONKEY:lag>.2?AVDISCARD_NONREF:AVDISCARD_DEFAULT;vc->skip_loop_filter=lag>.1||!plat_is_new?AVDISCARD_ALL:AVDISCARD_NONREF;
			if(t<skip_to-.02||(tmp->format!=AV_PIX_FMT_YUV420P&&tmp->format!=AV_PIX_FMT_YUVJ420P)||tmp->width<pl.vw||tmp->height<pl.vh)av_frame_unref(tmp);else{AVFrame*q=fq[fw%NF];av_frame_move_ref(q,tmp);q->opaque=NULL;q->pts=(int64_t)(t*1e6);__sync_synchronize();fw++;}did=true;}
		else if(r==AVERROR_EOF)vdone=true;else if(cnt(&vq)){AVPacket*p=vq.p[vq.r%NP];vq.r++;qbytes-=p->size;avcodec_send_packet(vc,p);av_packet_free(&p);did=true;}else if(eof){avcodec_send_packet(vc,NULL);did=true;}}
	// 3. read ahead
	if(!did&&!eof&&cnt(&vq)<NP-2&&cnt(&aq)<NP-2&&((as&&cnt(&aq)<24)||(vs&&cnt(&vq)<24))&&qbytes<(plat_is_new?8u<<20:3u<<20)){AVPacket*p=av_packet_alloc();if(av_read_frame(fc,p)<0){av_packet_free(&p);eof=true;}else{PQ*q=as&&p->stream_index==as->index?&aq:vs&&p->stream_index==vs->index?&vq:NULL;if(q){qbytes+=p->size;q->p[q->w%NP]=p;q->w++;}else{AVStream*s=fc->streams[p->stream_index];if(s->codecpar->codec_type==AVMEDIA_TYPE_SUBTITLE&&p->pts!=AV_NOPTS_VALUE)subs_packet(p->stream_index,p->pts*av_q2d(s->time_base)-tstart,p->duration*av_q2d(s->time_base),p->data,p->size);av_packet_free(&p);}}did=true;}
	plat_unlock(0);return did;}
static void fft(float*re,float*im,int n){for(int i=1,j=0;i<n;i++){int b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){float t=re[i];re[i]=re[j];re[j]=t;}}memset(im,0,n*sizeof(float));for(int L=2;L<=n;L*=2){float a=-2*PI_F/L,wr=cosf(a),wi=sinf(a);for(int i=0;i<n;i+=L){float cr=1,ci=0;for(int k=0;k<L/2;k++){int p=i+k,q=p+L/2;float x=re[q]*cr-im[q]*ci,y=re[q]*ci+im[q]*cr;re[q]=re[p]-x;im[q]=im[p]-y;re[p]+=x;im[p]+=y;float t=cr*wr-ci*wi;ci=cr*wi+ci*wr;cr=t;}}}}
static void meter(void){static float re[256],im[256];if(!pl.open||pl.paused||!as){for(int i=0;i<16;i++)pl.level[i]*=.9f;return;}long at=(long)(snd_played()*out_rate/2);if(at<256||at>(long)hist_w||hist_w-at>32000)return;for(int i=0;i<256;i++)re[i]=hist[(at-256+i)&32767]/32768.f*(.5f-.5f*cosf(2*PI_F*i/255));fft(re,im,256);
	float b=1;for(int k=0;k<16;k++){float e=powf(110.f,(k+1)/16.f);int lo=b,hi=CLAMP((int)e,lo+1,127);float m=0;for(int i=lo;i<hi;i++){float v=re[i]*re[i]+im[i]*im[i];if(v>m)m=v;}b=fmaxf(e,lo+1);if(b>126)b=126;float v=CLAMP((log10f(m+1e-6f)*10+18+k*.9f)/36,0,1);pl.level[k]=v>pl.level[k]?pl.level[k]+(v-pl.level[k])*.6f:pl.level[k]*.9f;}}
static bool list_shuffle(int d,bool wrap){int k=pl.it->kind,r;shuf_from();for(int t=0;t<kcount[k];t++){Item*it=shuf_step(d,wrap,&r);if(!it)return false;if(player_open(it)){sel[k]=r;return true;}}return false;}
void player_tick(void){
	static double was;double now=plat_time(),dt=CLAMP(now-was,0,.05);was=now;meter();if(!pl.open)return;
	if(hold){pl.fx-=dt;if(pl.fx<=0&&(pl.frame||pl.fx<-3||eof)){double c=player_pos();plat_lock(0);pl.fx=0;pl.fxload=false;hold=false;last_c=c;last_t=now;go();plat_unlock(0);}}
	double c=player_pos();shown_c=c;
	if(vs&&(!pl.paused||!pl.frame)){int best=-1;while(fr<fw){__sync_synchronize();double t=fq[fr%NF]->pts/1e6;if(t>c+.008&&pl.frame)break;if(best>=0){av_frame_unref(fq[best%NF]);__sync_synchronize();}best=fr;if(fw-fr>1){double t2=fq[(fr+1)%NF]->pts/1e6;if(t2<=c+.008){av_frame_unref(fq[fr%NF]);__sync_synchronize();fr++;pl.dropped++;best=-1;continue;}}break;}
		if(best>=0){AVFrame*f=fq[best%NF];const u8*p[3]={f->data[0],f->data[1],f->data[2]};int s[3]={f->linesize[0],f->linesize[1],f->linesize[2]};vti^=1;tex_yuv(vt[vti],p,s,pl.vw,pl.vh);pl.tex=vt[vti];if(!pl.frame&&!as){last_c=f->pts/1e6;last_t=plat_time();}pl.frame=true;pl.shown++;av_frame_unref(f);__sync_synchronize();fr++;}}
	if(eof&&(!as||(adone&&pcm_p>=pcm_n&&snd_played()>=written-.05))&&(!vs||(vdone&&fr==fw))&&!pl.ended){if(ch_on>=0){pl.it->done=true;pl.ended=true;ch_step(1);return;}if(pl.it->kind==K_MUSIC&&!save.shuffle&&(save.loop||pl.it!=lib_get(K_MUSIC,kcount[K_MUSIC]-1))){player_next(1);return;}if(save.shuffle&&kcount[pl.it->kind]>1&&list_shuffle(1,save.loop||pl.it->kind!=K_MUSIC))return;pl.ended=true;pl.paused=true;last_c=pl.dur;if(pl.it){pl.it->done=true;pl.it->pos=0;}}}
bool player_lid(void){return save.lid&&pl.open&&!pl.paused&&!pl.video;}
void player_next(int d){if(ch_on>=0){ch_step(d);return;}int k=pl.it?pl.it->kind:K_MUSIC,n=kcount[k];if(!n)return;if(save.shuffle&&pl.it){if(!list_shuffle(d,true)&&pl.open)player_seek(0);return;}int c=0;for(int i=0;i<n;i++)if(lib_get(k,i)==pl.it)c=i;for(int t=0;t<n;t++){c=(c+d+n)%n;if(player_open(lib_get(k,c))){sel[k]=c;return;}}}
