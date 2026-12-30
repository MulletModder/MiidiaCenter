#ifdef __3DS__
#include "app.h"
#include <malloc.h>
#include <time.h>
// Memory split: textures, sound and video come from linear memory, documents and decoders from the heap.
u32 __stacksize__=256*1024;
bool plat_is_new,snd_ok;static LightLock lk[2];static Thread th[2];static volatile bool run;static WorkFn fn[2];
const char*plat_path(const char*p){return p;}
void*plat_linear(size_t n){return linearAlloc(n);}void plat_linear_free(void*p){linearFree(p);}void plat_flush(void*p,size_t n){GSPGPU_FlushDataCache(p,n);}
void plat_clock(int*yday,float*hour){time_t t=time(NULL);struct tm*m=gmtime(&t);*yday=m->tm_yday;*hour=m->tm_hour+m->tm_min/60.f+m->tm_sec/3600.f;}
// ---- starting up: each step is shown on the bottom screen and kept in boot.txt, so a failed start explains itself
bool boot_safe,plat_dead;static bool booting=true;static char last_step[80]="nothing";
#define BOOT DATA_DIR"/boot.txt"
static void blog(const char*s,const char*mode){FILE*f=fopen(BOOT,mode);if(f){fprintf(f,"%s\n",s);fclose(f);}}
void boot_step(const char*w){snprintf(last_step,sizeof last_step,"%s",w);if(booting)printf(" %s\n",w);blog(w,"a");}
static void text_screen(void){gfxSetDoubleBuffering(GFX_BOTTOM,false);consoleInit(GFX_BOTTOM,NULL);printf("\n  %s %s\n\n",APP_NAME,VERSION);}
static void boot_begin(void){text_screen();lib_dirs();FILE*f=fopen(BOOT,"r");char l[96]="",p[96]="";if(f){while(fgets(l,sizeof l,f)){l[strcspn(l,"\n")]=0;if(l[0])snprintf(p,sizeof p,"%s",l);}fclose(f);if(strcmp(p,"ready")){boot_safe=true;printf(" The last start stopped at:\n  %s\n Trying a simpler start.\n\n",p);}}blog(APP_NAME" "VERSION,"w");if(boot_safe)boot_step("simple start");}
static void boot_ready(void){boot_step("ready");booting=false;gfxSetScreenFormat(GFX_BOTTOM,GSP_BGR8_OES);gfxSetDoubleBuffering(GFX_BOTTOM,true);}
void boot_fail(const char*why){plat_dead=true;text_screen();printf(" %s\n\n Last step: %s\n\n Please send a photo of this screen,\n or 3ds/MiidiaCenter/boot.txt.\n\n Hold START to close.\n",why,last_step);char b[160];snprintf(b,sizeof b,"error: %s",why);blog(b,"a");
	for(;;){gspWaitForVBlank();hidScanInput();if(hidKeysHeld()&KEY_START)svcExitProcess();}}
static u8 xstack[8192] __attribute__((aligned(8)));static ERRF_ExceptionData xdata;static volatile bool xonce;
static void on_crash(ERRF_ExceptionInfo*i,CpuRegisters*r){if(xonce)for(;;)svcSleepThread(1000000000);xonce=true;static char b[120];static const char*k[]={"prefetch","data","undefined","vfp"};snprintf(b,sizeof b,"Crash (%s) pc %08lx lr %08lx at %08lx",k[i->type&3],r->pc,r->lr,i->far);boot_fail(b);}
static void guard(void){threadOnException(on_crash,xstack+sizeof xstack,&xdata);}
double plat_time(void){return svcGetSystemTick()/(double)SYSCLOCK_ARM11;}
bool plat_text(char*b,int n,const char*hint){static SwkbdState k;char o[128];swkbdInit(&k,SWKBD_TYPE_WESTERN,2,n-1);swkbdSetInitialText(&k,b);swkbdSetHintText(&k,hint);swkbdSetValidation(&k,SWKBD_ANYTHING,0,0);swkbdSetFeatures(&k,SWKBD_DEFAULT_QWERTY);gfx_frame_end();SwkbdButton r=swkbdInputText(&k,o,sizeof o);while(!gfx_frame_begin())if(plat_dead)return false; // the keyboard takes the screens, so close the frame around it
	if(r==SWKBD_BUTTON_NONE)return swkbdGetResult(&k)<0&&swkbdGetResult(&k)!=SWKBD_BANNED_INPUT;if(r!=SWKBD_BUTTON_RIGHT)return false;snprintf(b,n,"%s",o);return true;}
bool plat_space(u64*r,u64*t){FS_ArchiveResource a;if(R_FAILED(FSUSER_GetSdmcArchiveResource(&a)))return false;*r=(u64)a.clusterSize*a.freeClusters;*t=(u64)a.clusterSize*a.totalClusters;return true;}
int plat_battery(void){u8 b=5;PTMU_GetBatteryLevel(&b);return b;}
void plat_lock(int i){LightLock_Lock(&lk[i]);}void plat_unlock(int i){LightLock_Unlock(&lk[i]);}
static void loop(void*a){guard();int i=(int)a;while(run){if(!fn[i]())svcSleepThread(i?8000000:3000000);else if(!i)svcSleepThread(50000);}}
void plat_worker_start(WorkFn m,WorkFn p){
	LightLock_Init(&lk[0]);LightLock_Init(&lk[1]);fn[0]=m;fn[1]=p;run=true;s32 pr=0x30;svcGetThreadPriority(&pr,CUR_THREAD_HANDLE);
	// media decoding: a New 3DS has a spare core for it, an older one shares the system core
	if(plat_is_new&&!boot_safe)th[0]=threadCreate(loop,(void*)0,256*1024,pr-1,2,false);
	if(!th[0]){APT_SetAppCpuTimeLimit(plat_is_new?80:70);th[0]=threadCreate(loop,(void*)0,256*1024,pr-1,1,false);}
	if(!th[0])th[0]=threadCreate(loop,(void*)0,256*1024,pr+1,-2,false);
	th[1]=threadCreate(loop,(void*)1,512*1024,pr+2,-2,false);}
void plat_worker_stop(void){run=false;for(int i=0;i<2;i++)if(th[i]){threadJoin(th[i],3000000000ULL);threadFree(th[i]);}}
static void(*xfn)(void);static void xloop(void*a){guard();xfn();}
void*plat_thread(void(*f)(void)){xfn=f;s32 pr=0x30;svcGetThreadPriority(&pr,CUR_THREAD_HANDLE);Thread t=NULL;if(plat_is_new&&!boot_safe)t=threadCreate(xloop,NULL,64*1024,pr,2,false);if(!t)t=threadCreate(xloop,NULL,64*1024,pr+1,-2,false);return t;} // beside the screens, and behind the music
void plat_join(void*t){if(t){threadJoin(t,U64_MAX);threadFree(t);}}
// ---- sound
#define NB 24
#define BF 2048
static ndspWaveBuf wb[NB];static s16*mem;static int head,tail,rate=44100;static u64 done;static double lastp;static LightLock sl;static bool paused_;
bool snd_init(void){LightLock_Init(&sl);if(R_FAILED(ndspInit()))return snd_ok=false;mem=linearAlloc(NB*BF*4);if(!mem){ndspExit();return snd_ok=false;}ndspSetOutputMode(NDSP_OUTPUT_STEREO);return snd_ok=true;}
void snd_exit(void){if(snd_ok){ndspChnWaveBufClear(0);ndspExit();}}
static void reset(void){ndspChnWaveBufClear(0);memset(wb,0,sizeof wb);head=tail=0;done=0;lastp=0;}
void snd_open(int r){if(!snd_ok)return;LightLock_Lock(&sl);rate=r;ndspChnReset(0);ndspChnSetInterp(0,NDSP_INTERP_POLYPHASE);ndspChnSetRate(0,r);ndspChnSetFormat(0,NDSP_FORMAT_STEREO_PCM16);reset();paused_=false;LightLock_Unlock(&sl);}
void snd_close(void){if(!snd_ok)return;LightLock_Lock(&sl);reset();LightLock_Unlock(&sl);}
void snd_flush(void){if(!snd_ok)return;LightLock_Lock(&sl);reset();ndspChnSetPaused(0,paused_);LightLock_Unlock(&sl);}
void snd_pause(bool p){if(!snd_ok)return;paused_=p;ndspChnSetPaused(0,p);}
static void reap(void){while(tail<head&&wb[tail%NB].status==NDSP_WBUF_DONE){done+=wb[tail%NB].nsamples;tail++;}}
int snd_space(void){if(!snd_ok)return 0;LightLock_Lock(&sl);reap();int n=head-tail<NB?BF:0;LightLock_Unlock(&sl);return n;}
void snd_write(const s16*p,int n){LightLock_Lock(&sl);int i=head%NB;s16*d=mem+i*BF*2;memcpy(d,p,n*4);DSP_FlushDataCache(d,n*4);memset(&wb[i],0,sizeof wb[i]);wb[i].data_vaddr=d;wb[i].nsamples=n;ndspChnWaveBufAdd(0,&wb[i]);head++;LightLock_Unlock(&sl);}
double snd_played(void){if(!snd_ok)return 0;LightLock_Lock(&sl);reap();u32 pos=0;if(tail<head&&wb[tail%NB].status==NDSP_WBUF_PLAYING){pos=ndspChnGetSamplePos(0);if(pos>wb[tail%NB].nsamples)pos=0;}double p=(done+pos)/(double)rate;if(p<lastp)p=lastp;lastp=p;LightLock_Unlock(&sl);return p;}
void snd_volume(float v){if(!snd_ok)return;float m[12]={v,v};ndspChnSetMix(0,m);}
// ---- main
int main(void){
	guard();gfxInitDefault();APT_CheckNew3DS(&plat_is_new);osSetSpeedupEnable(true);boot_begin();boot_step("files inside the app");if(R_FAILED(romfsInit()))boot_fail("The app's own files can't be read. Install it again.");ptmuInit();boot_step("graphics");gfx_init();app_init();
	if(!boot_safe){boot_step("sound");snd_init();}snd_volume(save.vol/100.f);boot_ready();
#ifdef TEST_FAIL
	{static int n;for(n=0;n<60;n++)gspWaitForVBlank();boot_fail("The graphics chip stopped answering.");}
#endif
	if(boot_safe)ui_toast("Simple start: no sound this time");
	u64 t=svcGetSystemTick();
	while(aptMainLoop()&&!want_quit&&!plat_dead){hidScanInput();u32 d=hidKeysDown(),h=hidKeysHeld(),u=hidKeysUp();touchPosition tp;hidTouchRead(&tp);circlePosition cp;hidCircleRead(&cp);static int lx,ly;Input in={0};
		#define K(a,b) {if(d&(a))in.down|=b;if(h&(a))in.held|=b;}
		K(KEY_A,B_A)K(KEY_B,B_B)K(KEY_X,B_X)K(KEY_Y,B_Y)K(KEY_L,B_L)K(KEY_R,B_R)K(KEY_DUP,B_UP)K(KEY_DDOWN,B_DOWN)K(KEY_DLEFT,B_LEFT)K(KEY_DRIGHT,B_RIGHT)K(KEY_START,B_START)K(KEY_SELECT,B_SELECT)K(KEY_ZL,B_ZL)K(KEY_ZR,B_ZR)
		in.touch=h&KEY_TOUCH;in.tdown=d&KEY_TOUCH;in.tup=u&KEY_TOUCH;if(in.touch){lx=tp.px;ly=tp.py;}in.tx=lx;in.ty=ly;in.cx=abs(cp.dx)>24?cp.dx/150.f:0;in.cy=abs(cp.dy)>24?cp.dy/150.f:0;
		// music and transfers go on with the lid closed: refuse to sleep and stop drawing. Anything else lets the console sleep.
		static bool stay;bool want=player_lid()||wifi_busy();if(want!=stay){stay=want;aptSetSleepAllowed(!want);}u8 open=1;if(want&&R_SUCCEEDED(PTMU_GetShellState(&open))&&!open){svcSleepThread(33000000);memset(&in,0,sizeof in);in.tx=lx;in.ty=ly;u64 n=svcGetSystemTick();app_tick(&in,CLAMP((n-t)/(float)SYSCLOCK_ARM11,.001f,.1f));t=n;continue;}
		u64 n=svcGetSystemTick();float dt=(n-t)/(float)SYSCLOCK_ARM11;t=n;if((h&KEY_START)&&(h&KEY_SELECT))break;
		// textures change during the tick, so wait until the GPU is done with the last frame
		if(app_rest(&in)){gspWaitForVBlank();app_tick(&in,CLAMP(dt,.001f,.1f));continue;}
		if(!gfx_frame_begin())continue;app_tick(&in,CLAMP(dt,.001f,.1f));app_draw();gfx_frame_end();}
	aptSetSleepAllowed(true);app_exit();snd_exit();gfx_exit();ptmuExit();romfsExit();return 0;}
#endif
#ifdef __3DS__
#include <time.h>
// newlib has no timegm; MuPDF needs it for document dates
time_t timegm(struct tm*t){int y=t->tm_year+1900,m=t->tm_mon+1;if(m<=2){y--;m+=12;}long d=365L*y+y/4-y/100+y/400+(153*(m-3)+2)/5+t->tm_mday-1-719468;return(time_t)d*86400+t->tm_hour*3600+t->tm_min*60+t->tm_sec;}
#endif
