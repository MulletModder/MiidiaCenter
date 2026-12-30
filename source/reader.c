// The reader: paginated text for books, decoded pages for comics and PDFs
#include "app.h"
#include <dirent.h>
#include <strings.h>
#include <ctype.h>
struct Reader rd={.panel=-1}; Tex*art_tex; float art_u,art_v;
#define SLOTS 5
#define CW 128
#define CH 256
static PageTex slot[SLOTS];static int slot_use[SLOTS],tick;
// shared with the worker, guarded by lock 1
static struct{char path[256];int gen,open_gen;int want[4];u32 have[64];bool fail[64];int pages;bool bad;int ready;int rw,rh;u16*buf;
	Item*cov;_Atomic int cov_state;char cov_path[256];bool cov_book,cov_check;char author[48];int cw,chh;u16*cbuf;u8*art;size_t artn;_Atomic int art_state;int aw,ah;u16*abuf;int np;Panel pn[MAXP];int cpage,cdone;Panel carea;int cw2,ch2;u16*zbuf;}W;
#define CZ 512
static Tex*zt;static Panel za;static int zp=-1;static float zu,zv;
static int have_page(int p){for(int i=0;i<SLOTS;i++)if(slot[i].tex&&slot[i].page==p)return i;return -1;}
// ---- worker side
static Zip*z;static char**names;static int nn;static bool is_pdf;static char dirp[256];
static int natcmp(const void*a,const void*b){const char*x=*(char*const*)a,*y=*(char*const*)b;while(*x&&*y){if(isdigit((u8)*x)&&isdigit((u8)*y)){unsigned long i=strtoul(x,(char**)&x,10),j=strtoul(y,(char**)&y,10);if(i!=j)return i<j?-1:1;}else{int c=tolower((u8)*x)-tolower((u8)*y);if(c)return c;x++;y++;}}return (u8)*x-(u8)*y;}
static void src_close(Zip**pz,char***pn,int*k){if(*pz)zip_close(*pz);*pz=NULL;for(int i=0;i<*k;i++)free((*pn)[i]);free(*pn);*pn=NULL;*k=0;}
#define PICS "jpg jpeg png webp"
static bool src_open(const char*path,Zip**pz,char***pn,int*k){*pz=NULL;*pn=NULL;*k=0;int cap=0;
	#define ADD(s) {if(*k==cap){cap=cap?cap*2:64;*pn=realloc(*pn,cap*sizeof(char*));}(*pn)[(*k)++]=strdup(s);}
	if(ext_is(path,"cbz zip epub")){*pz=zip_open(path);if(!*pz)return false;for(int i=0;i<zip_count(*pz);i++){const char*n=zip_name(*pz,i),*b=strrchr(n,'/');b=b?b+1:n;if(*b!='.'&&!strstr(n,"__MACOSX")&&ext_is(n,PICS))ADD(n)}}
	else{DIR*d=opendir(plat_path(path));if(!d)return false;struct dirent*e;while((e=readdir(d)))if(e->d_name[0]!='.'&&ext_is(e->d_name,PICS))ADD(e->d_name)closedir(d);}
	if(*k)qsort(*pn,*k,sizeof(char*),natcmp);return *k>0;}
static u8*src_read(const char*path,Zip*q,const char*name,size_t*n){if(q)return zip_read(q,zip_find(q,name),n,24u<<20);char p[520];snprintf(p,sizeof p,"%s/%s",path,name);FILE*f=fopen(plat_path(p),"rb");if(!f)return NULL;fseek(f,0,SEEK_END);long s=ftell(f);rewind(f);u8*b=s>0&&s<24<<20?malloc(s):NULL;if(b)*n=fread(b,1,s,f);fclose(f);return b;}
// results: 2 picture, 3 can't be read, 4 readable without a picture
static bool side_cover(void){static const char*x[]={".jpg",".jpeg",".png",".webp"};char p[300];const char*e=strrchr(W.cov_path,'.');int k=e?e-W.cov_path:(int)strlen(W.cov_path);for(int i=0;i<4;i++){snprintf(p,sizeof p,"%.*s%s",k,W.cov_path,x[i]);FILE*f=fopen(plat_path(p),"rb");if(!f)continue;fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);u8*d=n>0&&n<8<<20?malloc(n):NULL;bool ok=d&&fread(d,1,n,f)==(size_t)n&&decode_image(d,n,CW,CH,W.cbuf,&W.cw,&W.chh);free(d);fclose(f);if(ok)return true;}return false;}
static int book_cover(void){
	if(ext_is(W.cov_path,"pdf"))return pdfdoc_cover(W.cov_path,CW,CH,W.cbuf,&W.cw,&W.chh)?2:3;
	if(!doc_ok(W.cov_path))return 3;if(side_cover())return 2;
	if(ext_is(W.cov_path,"epub")){size_t n=0;u8*d=epub_cover(W.cov_path,&n,W.author,sizeof W.author);bool ok=d&&decode_image(d,n,CW,CH,W.cbuf,&W.cw,&W.chh);free(d);if(ok)return 2;}return 4;}
static int comic_first(void){
	if(ext_is(W.cov_path,"pdf"))return pdfdoc_cover(W.cov_path,CW,CH,W.cbuf,&W.cw,&W.chh)?2:3;
	Zip*q;char**nm;int k,r=3;if(src_open(W.cov_path,&q,&nm,&k)){size_t n=0;u8*d=src_read(W.cov_path,q,nm[0],&n);r=d&&decode_image(d,n,CW,CH,W.cbuf,&W.cw,&W.chh)?2:4;free(d);}src_close(&q,&nm,&k);return r;}
bool pages_step(void){
	static char path[256];int gen;plat_lock(1);bool re=W.gen!=W.open_gen;gen=W.gen;if(re)snprintf(path,sizeof path,"%s",W.path);plat_unlock(1);
	if(re){ src_close(&z,&names,&nn);pdfdoc_close();is_pdf=ext_is(path,"pdf");int pages=0;bool ok=false;if(path[0]){if(is_pdf)ok=pdfdoc_open(path,&pages);else{ok=src_open(path,&z,&names,&nn);pages=nn;snprintf(dirp,sizeof dirp,"%s",path);}}
		plat_lock(1);if(gen==W.gen){W.open_gen=gen;W.pages=pages;W.bad=path[0]&&!ok;W.ready=0;memset(W.fail,0,sizeof W.fail);}plat_unlock(1);return true;}
	int p=-1;plat_lock(1);if(!W.ready&&W.pages)for(int i=0;i<4;i++)if(W.want[i]>=0&&W.want[i]<W.pages){p=W.want[i];break;}plat_unlock(1);
	if(p>=0&&W.buf){int w=0,h=0;bool ok;if(is_pdf)ok=pdfdoc_page(p,1024,1024,W.buf,&w,&h);else{size_t n=0;u8*d=src_read(dirp,z,names[p],&n);ok=d&&decode_image(d,n,1024,1024,W.buf,&w,&h);free(d);}
		if(!ok){w=320;h=440;for(int y=0;y<h;y++)for(int x=0;x<w;x++)W.buf[y*1024+x]=((x+y)/12&1)?0xe71c:0xce59;}
		static Panel fp[MAXP];int np=ok?find_panels(W.buf,w,h,1024,fp):0;
		plat_lock(1);if(gen==W.gen){W.rw=w;W.rh=h;W.np=np;memcpy(W.pn,fp,sizeof fp);W.ready=p+1;}plat_unlock(1);return true;}
	// panel zoom: decode that part of the page again, sharp
	Panel a;int cp;plat_lock(1);cp=W.cdone?0:W.cpage;a=W.carea;plat_unlock(1);if(cp&&W.zbuf){int w=0,h=0;bool ok=false;if(cp<=nn||is_pdf){if(is_pdf)ok=pdfdoc_part(cp-1,&a,CZ,CZ,W.zbuf,&w,&h);else{size_t n=0;u8*d=src_read(dirp,z,names[cp-1],&n);img_crop=&a;ok=d&&decode_image(d,n,CZ,CZ,W.zbuf,&w,&h);img_crop=NULL;free(d);}}
		plat_lock(1);if(gen==W.gen&&W.cpage==cp&&!memcmp(&W.carea,&a,sizeof a)){W.cw2=ok?w:0;W.ch2=h;W.cdone=1;}plat_unlock(1);return true;}
	if(W.art_state==1&&W.abuf){bool ok=decode_image(W.art,W.artn,256,256,W.abuf,&W.aw,&W.ah);free(W.art);W.art=NULL;__sync_synchronize();W.art_state=ok?2:0;return true;}
	if(W.cov_state==1&&W.cbuf){W.author[0]=0;int r=W.cov_book?book_cover():comic_first();__sync_synchronize();W.cov_state=r;return true;}
	return false;}
void pages_exit(void){src_close(&z,&names,&nn);pdfdoc_close();}
// ---- covers and album art (main thread)
void cover_want(Item*it,bool check){if(it->cover_state||it->readable==2||(check&&it->readable)||W.cov_state)return;if(!W.cbuf)W.cbuf=malloc(CW*CH*2);if(!W.cbuf)return;W.cov=it;W.cov_book=it->kind==K_BOOK;W.cov_check=check;snprintf(W.cov_path,sizeof W.cov_path,"%s",it->path);it->cover_state=1;__sync_synchronize();W.cov_state=1;}
void cover_tick(void){
	if(W.cov_state>=2){int r=W.cov_state;Item*it=W.cov;bool live=it>=items&&it<items+nitems&&!strcmp(it->path,W.cov_path)&&it->cover_state==1;if(live){it->cover_state=0;if(r==3)lib_unreadable(it);else{it->readable=1;if(W.author[0])snprintf(it->author,sizeof it->author,"%s",W.author);if(!W.cov_check){it->cover_state=4;if(r==2&&(it->cover=tex_new(CW,CH,TEX_565))){tex_put(it->cover,W.cbuf,W.cw,W.chh,CW);it->cu=(W.cw-.5f)/CW;it->cv=(W.chh-.5f)/CH;it->cover_state=2;}}}}W.cov=NULL;W.cov_state=0;}
	if(W.art_state==2){if(!art_tex)art_tex=tex_new(256,256,TEX_565);if(art_tex){tex_put(art_tex,W.abuf,W.aw,W.ah,256);art_u=W.aw/256.f;art_v=W.ah/256.f;}W.art_state=0;}}
void art_set(const u8*d,size_t n){for(int i=0;i<200&&W.art_state==1;i++){
#ifdef __3DS__
		svcSleepThread(10000000);
#endif
	}W.art_state=0;tex_free(art_tex);art_tex=NULL;if(!d||!n)return;if(!W.abuf)W.abuf=malloc(256*256*2);W.art=malloc(n);if(!W.art||!W.abuf)return;memcpy(W.art,d,n);W.artn=n;__sync_synchronize();W.art_state=1;}
// ---- text layout. One function measures and draws, so pages always match.
typedef void(*Emit)(void*c,Font*f,float x,float y,const char*s);
static size_t lay(size_t p,Emit em,void*c){
	float y=0;Font*bf=FR[save.fsize];const char*t=rd.txt;
	while(p<rd.len){
		if(t[p]=='\x02'){if(y>0)return p;p++;continue;}
		bool start=p==0||t[p-1]=='\n'||t[p-1]=='\x02';bool head=false;if(start&&t[p]=='\x01'){head=true;}else if(!start){size_t q=p;while(q&&t[q-1]!='\n'&&t[q-1]!='\x02')q--;head=t[q]=='\x01';}
		Font*f=head?FRH:bf;int lh=text_h(f)+(head?0:save.fsize==0?0:-1);float pre=head&&start&&y>0?8:0;if(y+pre+lh>RD_H+3&&y>0)return p;
		if(head&&start&&y>RD_H*.6f)return p;y+=pre;if(t[p]=='\x01')p++;
		int ind=start&&!head&&y>0?14*16:0,w=ind;size_t s=p,brk=0,q=p;
		while(q<rd.len&&t[q]!='\n'&&t[q]!='\x02'){const char*r=t+q;u32 cp=utf8(&r);int a=glyph_adv(f,cp);if(cp==' ')brk=q;else if(w+a>RD_W*16){break;}w+=a;q=r-t;if((cp=='-'||cp==0x2014)&&w<RD_W*16)brk=q;}
		size_t e=q,n;if(q<rd.len&&t[q]!='\n'&&t[q]!='\x02'){if(brk>s)e=brk;n=e;while(n<rd.len&&t[n]==' ')n++;}else n=q<rd.len&&t[q]=='\n'?q+1:q;
		if(n<=p&&e<=s)n=p+1;
		if(em&&e>s){char b[600];size_t k=e-s<sizeof b-1?e-s:sizeof b-1;memcpy(b,t+s,k);b[k]=0;em(c,f,ind/16.f,y,b);}
		y+=lh;p=n;}
	return p;}
static void paginate(double budget,int until){double t0=plat_time();static int cap;if(!rd.pg){cap=256;rd.pg=malloc(cap*sizeof(int));rd.pg[0]=0;rd.npg=1;}
	for(int i=0;rd.loading;i++){size_t e=lay(rd.pg[rd.npg-1],NULL,NULL);while(e<rd.len&&(rd.txt[e]=='\x02'))e++;if(e>=rd.len){rd.loading=false;break;}if(rd.npg==cap){int*q=realloc(rd.pg,cap*2*sizeof(int));if(!q){rd.loading=false;break;}rd.pg=q;cap*=2;}rd.pg[rd.npg++]=e;if((int)e>until&&(i&7)==7&&plat_time()-t0>budget)break;if(budget<0&&(int)e>until)break;}
	rd.npages=rd.npg;}
void reader_relayout(void){if(!rd.is_text)return;int pos=rd.pg?rd.pg[rd.cur]:0;free(rd.pg);rd.pg=NULL;rd.loading=true;paginate(-1,pos);rd.cur=0;while(rd.cur+1<rd.npg&&rd.pg[rd.cur+1]<=pos)rd.cur++;}
static void want(void){int o[4]={rd.cur,rd.cur+1,rd.cur-1,plat_is_new?rd.cur+2:-1},k=0;plat_lock(1);for(int i=0;i<4;i++)W.want[i]=-1;for(int i=0;i<4;i++)if(o[i]>=0&&(!rd.npages||o[i]<rd.npages)&&have_page(o[i])<0&&W.ready!=o[i]+1)W.want[k++]=o[i];plat_unlock(1);}
void reader_close(void){if(rd.it){if(rd.is_text&&rd.pg)rd.it->pos=rd.pg[rd.cur];lib_save();}free(rd.txt);free(rd.pg);if(rd.pfull)vw.full=false;memset(&rd,0,sizeof rd);rd.panel=-1;tex_free(zt);zt=NULL;zp=-1;plat_lock(1);W.path[0]=0;W.gen++;W.pages=0;W.ready=0;W.cpage=0;W.cdone=0;for(int i=0;i<4;i++)W.want[i]=-1;plat_unlock(1);for(int i=0;i<SLOTS;i++){tex_free(slot[i].tex);slot[i].tex=NULL;}}
bool reader_open(Item*it){
	reader_close();rd.it=it;rd.zoom=1;rd.is_text=it->kind==K_BOOK&&!ext_is(it->path,"pdf");
	if(rd.is_text){rd.txt=doc_text(it->path,&rd.len);if(!rd.txt){snprintf(rd.err,sizeof rd.err,"No readable text in this file.");rd.it=NULL;return false;}it->total=rd.len;rd.loading=true;paginate(-1,it->pos);while(rd.cur+1<rd.npg&&rd.pg[rd.cur+1]<=it->pos)rd.cur++;return true;}
	if(!W.buf)W.buf=plat_linear(1024*1024*2);if(!W.buf){snprintf(rd.err,sizeof rd.err,"Not enough memory.");rd.it=NULL;return false;}
	plat_lock(1);snprintf(W.path,sizeof W.path,"%s",it->path);W.gen++;W.pages=0;W.ready=0;W.bad=false;plat_unlock(1);rd.cur=it->pos;rd.loading=true;return true;}
void reader_go(int p){if(!rd.it||!rd.npages)return;p=CLAMP(p,0,rd.npages-1);if(p==rd.cur)return;rd.flipdir=p>rd.cur?1:-1;rd.flip=1;if(p==rd.cur+1)save.pages++;rd.cur=p;rd.sy=0;rd.sx=0;if(rd.panel>=0)rd.panel=rd.flipdir>0?0:MAXP;
	rd.it->pos=rd.is_text?rd.pg[p]:p;if(!rd.is_text)rd.it->total=rd.npages;if(p==rd.npages-1&&!rd.loading&&!rd.it->done){rd.it->done=true;ui_toast(rd.it->kind==K_BOOK?"Finished! Counted as a book you read.":"Finished! Counted as a comic you read.");lib_save();}}
// ---- panel zoom
static bool same(Panel*a,Panel*b){return !memcmp(a,b,sizeof*a);}
static void panel_tick(float dt){static int vp=-1;PageTex*t=rd.panel>=0?reader_tex(rd.cur):NULL;if(rd.panel<0)vp=-1;if(!t||!t->np)return;if(rd.panel>=t->np)rd.panel=t->np-1;Panel*p=&t->pn[rd.panel];
	if(vp!=rd.cur)rd.view=vp<0?(Panel){0,0,1,1}:*p;vp=rd.cur;Panel q=*p;if(rd.pclose){q.w*=.5f;q.h*=.5f;rd.pcx=CLAMP(rd.pcx,0,1);rd.pcy=CLAMP(rd.pcy,0,1);q.x+=rd.pcx*q.w;q.y+=rd.pcy*q.h;}float k=fminf(1,dt*(rd.pclose?20:11));rd.view.x+=(q.x-rd.view.x)*k;rd.view.y+=(q.y-rd.view.y)*k;rd.view.w+=(q.w-rd.view.w)*k;rd.view.h+=(q.h-rd.view.h)*k;
	if(!W.zbuf&&!(W.zbuf=malloc(CZ*CZ*2)))return;
	int got=0,gw=0,gh=0;Panel ga;plat_lock(1);if(W.cdone&&W.cpage){got=W.cpage;gw=W.cw2;gh=W.ch2;ga=W.carea;}plat_unlock(1); // the worker leaves zbuf alone until a new part is asked for
	if(got&&(zp!=got-1||!same(&za,&ga))){if(gw>0&&(zt||(zt=tex_new(CZ,CZ,TEX_565)))){tex_put(zt,W.zbuf,gw,gh,CZ);za=ga;zp=got-1;zu=(gw-.5f)/CZ;zv=(gh-.5f)/CZ;}else got=-1;}
	plat_lock(1);if((!W.cpage||W.cdone)&&(W.cpage!=rd.cur+1||!same(&W.carea,p))){W.carea=*p;W.cdone=0;W.cpage=rd.cur+1;}plat_unlock(1);}
Tex*reader_crisp(Panel*a,float*u,float*v){PageTex*t=rd.panel>=0?reader_tex(rd.cur):NULL;if(!t||!zt||zp!=rd.cur||rd.panel>=t->np||!same(&za,&t->pn[rd.panel]))return NULL;*a=za;*u=zu;*v=zv;return zt;}
void panel_off(void){rd.pclose=false;if(rd.pfull){vw.full=false;rd.pfull=false;}rd.panel=-1;}
static void panel_on(int i){rd.pclose=false;rd.panel=i;rd.pfull=!(pl.open&&pl.video);if(rd.pfull){room_go(0);vw.full=true;}}
void panel_at(float x,float y){PageTex*t=reader_tex(rd.cur);if(!t||!t->np)return;int b=0;float bd=1e9f;for(int i=0;i<t->np;i++){Panel*p=&t->pn[i];float dx=fmaxf(0,fmaxf(p->x-x,x-p->x-p->w)),dy=fmaxf(0,fmaxf(p->y-y,y-p->y-p->h)),d=(dx*dx+dy*dy)*100+fabsf(p->y+p->h/2-y)*.01f;if(d<bd){bd=d;b=i;}}panel_on(b);}
void panel_step(int d){rd.pclose=false;PageTex*t=reader_tex(rd.cur);if(!t)return;int i=rd.panel+d;if(i>=0&&i<t->np){rd.panel=i;return;}if(i<0?rd.cur>0:rd.cur<rd.npages-1)reader_go(rd.cur+(i<0?-1:1));else ui_toast(i<0?"This is the first panel.":"That was the last panel.");}
void reader_tick(float dt){
	rd.flip=fmaxf(0,rd.flip-dt*3);if(!rd.it)return;tick++;
	if(rd.is_text){if(rd.loading)paginate(plat_is_new?.004:.006,0);return;}
	plat_lock(1);bool open=W.gen==W.open_gen;int pages=W.pages;bool bad=W.bad;int ready=W.ready;plat_unlock(1);
	if(open&&bad){char t[96];snprintf(t,sizeof t,"%.60s can't be opened.",rd.it->title);reader_close();snprintf(rd.err,sizeof rd.err,"%.79s",t);ui_toast("That file can't be opened.");return;}
	if(open&&pages){rd.npages=pages;rd.it->total=pages;rd.cur=CLAMP(rd.cur,0,pages-1);rd.loading=have_page(rd.cur)<0;}
	if(ready){int b=-1;for(int i=0;i<(plat_is_new?5:3);i++){if(!slot[i].tex){b=i;break;}if(abs(slot[i].page-rd.cur)>1&&(b<0||slot_use[i]<slot_use[b]))b=i;}
		if(b<0)b=0;int tw=8,th=8;while(tw<W.rw)tw*=2;while(th<W.rh)th*=2;PageTex*s=&slot[b];if(!s->tex||tex_w(s->tex)!=tw||tex_h(s->tex)!=th){tex_free(s->tex);s->tex=tex_new(tw,th,TEX_565);}
		if(s->tex){tex_put(s->tex,W.buf,W.rw,W.rh,1024);s->page=ready-1;s->w=W.rw;s->h=W.rh;s->np=W.np;memcpy(s->pn,W.pn,sizeof s->pn);slot_use[b]=tick;}plat_lock(1);W.ready=0;plat_unlock(1);}
	want();panel_tick(dt);}
PageTex*reader_tex(int p){int i=have_page(p);if(i<0)return NULL;slot_use[i]=tick;return &slot[i];}
typedef struct{float x,y;u32 c;}E2;static void em2(void*c,Font*f,float x,float y,const char*s){E2*e=c;text(f,e->x+x,e->y+y,e->c,s);}
typedef struct{const float*o,*r,*d;int fl;}E3;static void em3(void*c,Font*f,float x,float y,const char*s){E3*e=c;float o[3];for(int i=0;i<3;i++)o[i]=e->o[i]+e->r[i]*x+e->d[i]*y;text3(f,o,e->r,e->d,0,HEX(0x3a2c22),s,e->fl);}
void reader_draw(float x,float y,float w,float h){if(rd.is_text){E2 e={x,y,HEX(0x2e241c)};lay(rd.pg[rd.cur],em2,&e);}}
// o: top left corner, r/d: unit vectors per page pixel (RD_W wide)
void reader_draw_page3(int p,const float o[3],const float r[3],const float d[3],float w,float h,int fl){if(rd.is_text&&p>=0&&p<rd.npg){E3 e={o,r,d,fl};lay(rd.pg[p],em3,&e);}}
// the panel fills a W x H screen; the rest of the page stays around it, dimmed
void panel_draw(float w,float h,float a){PageTex*t=reader_tex(rd.cur);if(!t||!t->np)return;Panel v=rd.view,p=t->pn[CLAMP(rd.panel,0,t->np-1)];float s=fminf(w/(v.w*t->w),h/(v.h*t->h)),pw=t->w*s,ph=t->h*s,x=w/2-(v.x+v.w/2)*pw,y=h/2-(v.y+v.h/2)*ph,U=(t->w-.5f)/tex_w(t->tex),V=(t->h-.5f)/tex_h(t->tex);
	clip_y(0,h);image(t->tex,x,y,pw,ph,0,0,U,V,alpha(HEX(0x4a4a52),a));Panel c;float cu,cv;Tex*q=reader_crisp(&c,&cu,&cv);if(q)image(q,x+c.x*pw,y+c.y*ph,c.w*pw,c.h*ph,0,0,cu,cv,alpha(0xffffffff,a));else image(t->tex,x+p.x*pw,y+p.y*ph,p.w*pw,p.h*ph,p.x*U,p.y*V,(p.x+p.w)*U,(p.y+p.h)*V,alpha(0xffffffff,a));clip_y(0,0);}
