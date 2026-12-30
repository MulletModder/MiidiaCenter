#ifndef __3DS__
// PC test build: runs a script of inputs against the real app code, saves screenshots, and records the sound.
// script lines: wait N | tap X Y | down X Y | move X Y | up | press NAME | hold NAME N | pad X Y N | shot FILE | state | real N
#include "app.h"
#include <unistd.h>
#include <time.h>
#include <pthread.h>
bool plat_is_new=true,snd_ok=true;static double vt;static int realtime;
const char*plat_path(const char*p){static __thread char b[8][600];static __thread int i;const char*r=getenv("DEN_ROMFS"),*s=getenv("DEN_SD");i=(i+1)&7;if(!strncmp(p,"romfs:/",7))snprintf(b[i],600,"%s/%s",r?r:"romfs",p+7);else if(!strncmp(p,"sdmc:/",6))snprintf(b[i],600,"%s/%s",s?s:"host/sd",p+6);else return p;return b[i];}
void*plat_linear(size_t n){return malloc(n);}void plat_linear_free(void*p){free(p);}void plat_flush(void*p,size_t n){}
double plat_time(void){if(realtime){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}return vt;}
#include <sys/statvfs.h>
bool plat_space(u64*r,u64*t){const char*e=getenv("DEN_FREE");struct statvfs v;if(statvfs(plat_path("sdmc:/"),&v))return false;*t=e?32ull<<30:(u64)v.f_blocks*v.f_frsize;*r=e?strtoull(e,NULL,10)<<20:(u64)v.f_bavail*v.f_frsize;return true;}
int plat_battery(void){return 5;}bool plat_text(char*b,int n,const char*h){const char*t=getenv("DEN_TEXT");if(t)snprintf(b,n,"%s",t);return true;}static pthread_mutex_t mx[3];static _Atomic bool threads;static _Atomic bool run_;static pthread_t tid[2];static WorkFn w0,w1;
static void lk(int i){if(threads){int e=pthread_mutex_lock(&mx[i]);if(e){fprintf(stderr,"LOCK ERROR %d %d\n",i,e);abort();}}}static void ulk(int i){if(threads)pthread_mutex_unlock(&mx[i]);}
void plat_lock(int i){lk(i);}void plat_unlock(int i){ulk(i);}
static void*thr(void*a){WorkFn f=a?w1:w0;while(run_)if(!f())usleep(2000);return NULL;}
void plat_worker_start(WorkFn a,WorkFn b){w0=a;w1=b;threads=getenv("DEN_THREADS")!=NULL;if(threads){pthread_mutexattr_t t;pthread_mutexattr_init(&t);pthread_mutexattr_settype(&t,PTHREAD_MUTEX_ERRORCHECK);for(int i=0;i<3;i++)pthread_mutex_init(&mx[i],&t);run_=true;for(long i=0;i<2;i++)pthread_create(&tid[i],NULL,thr,(void*)i);}}
void plat_worker_stop(void){if(threads){run_=false;for(int i=0;i<2;i++)pthread_join(tid[i],NULL);threads=false;}}
static void*xthr(void*a){((void(*)(void))a)();return NULL;}void*plat_thread(void(*f)(void)){static pthread_t t;return pthread_create(&t,NULL,xthr,(void*)f)?NULL:&t;}void plat_join(void*t){if(t)pthread_join(*(pthread_t*)t,NULL);}
#define CAP 24576
static s16 q[CAP*2];static long wr;static double pd;static int rate=44100;static bool ps;static FILE*wav;long snd_total,snd_under;
bool snd_init(void){return true;}void snd_exit(void){}void snd_open(int r){lk(2);rate=r;wr=0;pd=0;ps=false;ulk(2);}void snd_close(void){lk(2);wr=0;pd=0;ulk(2);}void snd_flush(void){lk(2);wr=0;pd=0;ulk(2);}void snd_pause(bool p){lk(2);ps=p;ulk(2);}void snd_volume(float v){}
int snd_space(void){lk(2);int r=CAP-(wr-(long)pd)>=2048?2048:0;ulk(2);return r;}void snd_write(const s16*p,int n){lk(2);for(int i=0;i<n;i++){q[(wr%CAP)*2]=p[i*2];q[(wr%CAP)*2+1]=p[i*2+1];wr++;}if(getenv("DEN_WAV")){if(!wav)wav=fopen(getenv("DEN_WAV"),"wb");fwrite(p,4,n,wav);}snd_total+=n;ulk(2);}
double snd_played(void){lk(2);double r=pd/rate;ulk(2);return r;}
static void adv(float dt){lk(2);if(!ps&&wr){pd+=dt*rate;if(pd>wr){pd=wr;snd_under++;}}ulk(2);}
extern u8 fb[3][400*240*4];extern int host_verts;extern long host_texmem;extern float host_slider;
static void shot(const char*f){FILE*o=fopen(f,"wb");fprintf(o,"P6 400 480 255\n");for(int y=0;y<480;y++)for(int x=0;x<400;x++){u8 k[4]={8,8,8,255};const u8*p=k;if(y<240)p=fb[0]+(y*400+x)*4;else if(x>=40&&x<360)p=fb[2]+((y-240)*320+x-40)*4;fwrite(p,1,3,o);}fclose(o);}
static Input in;static bool draw_all;static int maxv;static void frame(bool d){float dt=1/60.f;vt+=dt;adv(dt);if(!threads){for(int i=0;i<60&&w0();i++);for(int i=0;i<2&&w1();i++);}else usleep(16000);bool rest=app_rest(&in);app_tick(&in,dt);if(d||(draw_all&&!rest)){gfx_frame_begin();app_draw();gfx_frame_end();if(host_verts>maxv)maxv=host_verts;}in.down=0;in.tdown=in.tup=false;if(realtime)usleep(3000);}
static int key(const char*s){static const char*n[]={"A","B","X","Y","L","R","UP","DOWN","LEFT","RIGHT","START","SELECT","ZL","ZR"};for(int i=0;i<14;i++)if(!strcmp(n[i],s))return 1<<i;fprintf(stderr,"bad key %s\n",s);exit(2);}
bool boot_safe,plat_dead;void boot_step(const char*s){(void)s;}void boot_fail(const char*s){fprintf(stderr,"%s\n",s);exit(3);}
static float ck_h=-1;static int ck_d=172;void plat_clock(int*d,float*h){*d=ck_d;*h=ck_h<0?20:ck_h;}
int main(int c,char**v){if(getenv("DEN_OLD"))plat_is_new=false;gfx_init();snd_init();app_init();FILE*f=c>1?fopen(v[1],"r"):stdin;char l[512];
	while(fgets(l,sizeof l,f)){char k[32],a[400];int x,y,n;float fx,fy;if(sscanf(l,"%31s",k)!=1||*k=='#')continue;
		if(!strcmp(k,"wait")&&sscanf(l,"%*s %d",&n)==1)for(;n--;)frame(false);else if(!strcmp(k,"tap")&&sscanf(l,"%*s %d %d",&x,&y)==2){in.tx=x;in.ty=y;in.touch=in.tdown=true;frame(false);frame(false);in.touch=false;in.tup=true;frame(false);}
		else if(!strcmp(k,"down")&&sscanf(l,"%*s %d %d",&x,&y)==2){in.tx=x;in.ty=y;in.touch=in.tdown=true;frame(false);}else if(!strcmp(k,"move")&&sscanf(l,"%*s %d %d",&x,&y)==2){int x0=in.tx,y0=in.ty;for(int i=1;i<=8;i++){in.tx=x0+(x-x0)*i/8;in.ty=y0+(y-y0)*i/8;frame(false);}}else if(!strcmp(k,"up")){in.touch=false;in.tup=true;frame(false);}
		else if(!strcmp(k,"press")&&sscanf(l,"%*s %31s",a)==1){in.down=in.held=key(a);frame(false);in.held=0;frame(false);}else if(!strcmp(k,"hold")&&sscanf(l,"%*s %31s %d",a,&n)==2){in.down=in.held=key(a);for(;n--;)frame(false);in.held=0;}
		else if(!strcmp(k,"pad")&&sscanf(l,"%*s %f %f %d",&fx,&fy,&n)==3){in.cx=fx;in.cy=fy;for(;n--;)frame(false);in.cx=in.cy=0;}else if(!strcmp(k,"slider"))sscanf(l,"%*s %f",&host_slider);else if(!strcmp(k,"drawall"))draw_all=true;
		else if(!strcmp(k,"clock")&&sscanf(l,"%*s %d %f",&n,&fx)==2){ck_d=n;ck_h=fx;}
		else if(!strcmp(k,"real")&&sscanf(l,"%*s %d",&n)==1){realtime=1;double t=plat_time();while(plat_time()-t<n)frame(false);realtime=0;}
		else if(!strcmp(k,"shot")&&sscanf(l,"%*s %399s",a)==1){frame(true);shot(a);}
		else if(!strcmp(k,"state"))printf("tab=%d st=%d books=%d comics=%d vids=%d songs=%d movies=%d ch=%d on=%d panel=%d subs=%d | read=%s text=%d page=%d/%d load=%d err=%s | play=%s open=%d paused=%d ended=%d pos=%.2f/%.2f shown=%d dropped=%d err=%s | verts=%d maxv=%d texKB=%ld under=%ld count=%d/%d wifi=%s\n",tab,vw.st,kcount[0],kcount[1],kcount[2],kcount[3],kcount[4],nchans,ch_on,rd.panel,subs_count(),rd.it?rd.it->title:"-",rd.is_text,rd.cur,rd.npages,rd.loading,rd.err,pl.it?pl.it->title:"-",pl.open,pl.paused,pl.ended,player_pos(),pl.dur,pl.shown,pl.dropped,pl.err,host_verts,maxv,host_texmem/1024,snd_under,save.books,save.comics,wifi_msg);
		else{fprintf(stderr,"bad line %s",l);return 2;}}
	app_exit();if(wav)fclose(wav);return 0;}
#endif
