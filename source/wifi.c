// Adding files over Wi-Fi: a tiny web server that only runs while the Add screen has it switched on
#include "app.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <strings.h>
#include <malloc.h>
char wifi_addr[64],wifi_msg[128];int wifi_got,wifi_wait;float wifi_part=-1;bool wifi_on;
static int ls=-1,cs=-1;static char hdr[8192];static int hn;static FILE*of;static char part[320],dest[320],shown[96];static long left,total;static double seen;static u8*buf,*sbuf;static void*th;static volatile bool quit;static volatile double last_in;Incoming wi;static long rn_;static double rt_;
#define BUFN 65536
#define SBUF 131072   // the SD card likes few, large writes
#ifdef __3DS__
#define PORT 8080
static u32*soc;
#else
#define PORT 18080
#endif
static void drop_client(void){wifi_part=-1;wi.rate=0;if(cs>=0)close(cs);cs=-1;hn=0;left=0;if(of){fclose(of);of=NULL;remove(plat_path(part));}}
static void reply(int code,const char*type,const char*b){char h[256];int n=strlen(b);int k=snprintf(h,sizeof h,"HTTP/1.1 %d %s\r\nContent-Type: %s; charset=utf-8\r\nContent-Length: %d\r\nConnection: close\r\nX-Frame-Options: DENY\r\n\r\n",code,code==200?"OK":"Error",type,n);
	const char*p[2]={h,b};int m[2]={k,n};for(int i=0;i<2;i++){int o=0,tries=0;while(o<m[i]&&tries<200){int r=send(cs,p[i]+o,m[i]-o,0);if(r>0){o+=r;tries=0;}else if(r<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){tries++;
#ifdef __3DS__
		svcSleepThread(5000000);
#else
		usleep(5000);
#endif
	}else break;}}
	shutdown(cs,SHUT_WR);for(int t=0;t<60;t++){char z[512];int r=recv(cs,z,sizeof z,0);if(r==0||(r<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK))break;if(r<0){ // let the last of it leave before closing
#ifdef __3DS__
		svcSleepThread(5000000);
#else
		usleep(5000);
#endif
	}}
	drop_client();}
static void serve(void);
bool wifi_busy(void){return wifi_on&&plat_time()-last_in<20;}
bool wifi_start(void){
	wifi_got=wifi_wait=0;remove(plat_path(DATA_DIR"/upload.part"));if(!buf)buf=malloc(BUFN);if(!sbuf)sbuf=malloc(SBUF);memset(&wi,0,sizeof wi);{u64 r,t;if(plat_space(&r,&t))wi.room=r;}if(!buf){snprintf(wifi_msg,sizeof wifi_msg,"Not enough memory.");return false;}
#ifdef __3DS__
	if(!soc){soc=memalign(0x1000,0x80000);if(!soc||R_FAILED(socInit(soc,0x80000))){free(soc);soc=NULL;snprintf(wifi_msg,sizeof wifi_msg,"Turn on Wi-Fi first.");return false;}}
	u32 ip=gethostid();
#ifdef TEST_WIFI
	{FILE*f=fopen(DATA_DIR"/net.txt","w");if(f){fprintf(f,"ip %08lx\n",ip);fclose(f);}if(!ip||ip==0xffffffff)ip=0x0100007f;}
#endif
#else
	u32 ip=htonl(0x7f000001);
#endif
	if(!ip||ip==0xffffffff){snprintf(wifi_msg,sizeof wifi_msg,"Turn on Wi-Fi first.");return false;}
	ls=socket(AF_INET,SOCK_STREAM,0);struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_port=htons(PORT);
#ifdef __3DS__
	a.sin_addr.s_addr=ip;
#else
	int one=1;setsockopt(ls,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);a.sin_addr.s_addr=ip;
#endif
	if(ls>=0){int rb=65536;setsockopt(ls,SOL_SOCKET,SO_RCVBUF,&rb,sizeof rb);}
	if(ls<0||bind(ls,(struct sockaddr*)&a,sizeof a)||listen(ls,4)){if(ls>=0)close(ls);ls=-1;snprintf(wifi_msg,sizeof wifi_msg,"The network didn't start. Try again.");return false;}
	fcntl(ls,F_SETFL,fcntl(ls,F_GETFL,0)|O_NONBLOCK);struct in_addr i={.s_addr=ip};snprintf(wifi_addr,sizeof wifi_addr,"http://%s:%d",inet_ntoa(i),PORT);snprintf(wifi_msg,sizeof wifi_msg,"Waiting for files");quit=false;last_in=-99;th=plat_thread(serve);if(!th){close(ls);ls=-1;snprintf(wifi_msg,sizeof wifi_msg,"Not enough memory.");return false;}wifi_on=true;return true;}
void wifi_stop(void){if(!wifi_on)return;quit=true;plat_join(th);th=NULL;drop_client();if(ls>=0)close(ls);ls=-1;wifi_on=false;
#ifdef __3DS__
	if(soc){socExit();free(soc);soc=NULL;}
#endif
}
static int hexv(int c){return c>='0'&&c<='9'?c-'0':(c|32)>='a'&&(c|32)<='f'?(c|32)-'a'+10:-1;}
// subtitles belong next to their video: "Film.srt" and "Film.en.srt" to "Film.mp4"
static int sub_home(const char*n,bool movies){static const char*x[]={"mp4","m4v","mov","3gp"};static const int K[2]={K_MOVIE,K_VIDEO};char st[200],p[320];snprintf(st,sizeof st,"%s",n);for(int c=0;c<2;c++){char*d=strrchr(st,'.');if(!d||d==st)break;*d=0;for(int k=0;k<2;k++)for(int i=0;i<4;i++){snprintf(p,sizeof p,DATA_DIR"/%s/%s.%s",kind_dir[K[k]],st,x[i]);FILE*f=fopen(plat_path(p),"rb");if(f){fclose(f);return K[k];}}}return movies?K_MOVIE:K_VIDEO;}
static void send_file(const char*type,const char*path){FILE*f=fopen(plat_path(path),"rb");char*d=NULL;long n=0;if(f){fseek(f,0,SEEK_END);n=ftell(f);rewind(f);d=malloc(n+1);if(d){n=fread(d,1,n,f);d[n]=0;}fclose(f);}if(d)reply(200,type,d);else reply(500,"text/plain","Not enough memory");free(d);}
// "One.mp4/Two%20.epub": what the browser will send after this
static void names(const char*s){int n=0,k=0;static char o[5][64];while(*s==' ')s++;for(;n<5;s++){int c=(u8)*s;if(c=='/'||c<32){o[n][k]=0;if(k)n++;k=0;if(c<32)break;continue;}if(c=='%'&&hexv(s[1])>=0&&hexv(s[2])>=0){c=hexv(s[1])*16+hexv(s[2]);s+=2;if(c<32)c='_';}if(k<63)o[n][k++]=c;}wi.nnext=0;memcpy(wi.next,o,sizeof o);wi.nnext=n;}
static void begin(void){ // headers are complete
	char*e=strstr(hdr,"\r\n\r\n")+4;int extra=hn-(e-hdr);e[-2]=0;
	if(!strncmp(hdr,"GET / ",6)){send_file("text/html","romfs:/web/index.html");return;}if(!strncmp(hdr,"GET /subs.js ",13)){send_file("text/javascript","romfs:/web/subs.js");return;}if(!strncmp(hdr,"GET /status ",12)){u64 r=0,t=0;plat_space(&r,&t);char j[120];snprintf(j,sizeof j,"{\"free\":%llu,\"total\":%llu,\"version\":\"%s\"}",(unsigned long long)r,(unsigned long long)t,VERSION);reply(200,"application/json",j);return;}if(strncmp(hdr,"PUT /up/",8)){reply(404,"text/plain","Not found");return;}
	char*s=strchr(hdr+8,'/');char to[32]="";if(s)snprintf(to,sizeof to,"%.*s",(int)(s-hdr-8),hdr+8);bool comics=strstr(to,"comics"),movies=strstr(to,"movies");char name[200];int n=0;if(!s){reply(404,"text/plain","Not found");return;}for(s++;*s&&*s!=' '&&n<180;s++){int c=(u8)*s;if(c=='%'&&hexv(s[1])>=0&&hexv(s[2])>=0){c=hexv(s[1])*16+hexv(s[2]);s+=2;}if(c<32||strchr("/\\:*?\"<>|",c))c='_';if(c=='.'&&!n)c='_';name[n++]=c;}name[n]=0;
	long len=-1;wifi_wait=0;wi.nnext=0;for(char*l=hdr;(l=strstr(l,"\r\n"));){l+=2;if(!strncasecmp(l,"X-Waiting:",10))wifi_wait=CLAMP(atoi(l+10),0,9999);if(!strncasecmp(l,"X-Next:",7))names(l+7);if(!strncasecmp(l,"Content-Length:",15))len=strtol(l+15,NULL,10);}
	bool pic=ext_is(name,"jpg jpeg png webp"),over=pic||ext_is(name,"srt vtt");int k=pic?K_BOOK:ext_is(name,"mp4 m4v mov 3gp")?(movies?K_MOVIE:K_VIDEO):ext_is(name,"srt vtt")?sub_home(name,movies):ext_is(name,"mp3 m4a aac ogg opus flac wav")?K_MUSIC:ext_is(name,"cbz zip")?K_COMIC:ext_is(name,"pdf")?(comics?K_COMIC:K_BOOK):ext_is(name,"txt md epub docx html htm fb2 odt rtf log csv")?K_BOOK:-1;
	if(k<0){reply(415,"text/plain","this file type isn't supported");return;}if(len<=0){reply(411,"text/plain","the file is empty");return;}{u64 r,t;if(plat_space(&r,&t)&&(u64)len+(2<<20)>r){char a[24],b[24],m[96];size_text(a,24,len);size_text(b,24,r);snprintf(m,sizeof m,"it needs %s and the SD card has %s free",a,b);snprintf(wifi_msg,sizeof wifi_msg,"No room for %.90s",name);reply(507,"text/plain",m);return;}}
	char stem[200];snprintf(stem,sizeof stem,"%s",name);char*dot=strrchr(stem,'.');*dot=0;const char*ex=strrchr(name,'.');for(int i=1;i<100;i++){if(i==1)snprintf(dest,sizeof dest,DATA_DIR"/%s/%s",kind_dir[k],name);else snprintf(dest,sizeof dest,DATA_DIR"/%s/%s (%d)%s",kind_dir[k],stem,i,ex);FILE*t=fopen(plat_path(dest),"rb");if(!t)break;fclose(t);if(over)break;if(i==99){reply(409,"text/plain","there are too many copies already");return;}}
	snprintf(part,sizeof part,DATA_DIR"/upload.part");snprintf(shown,sizeof shown,"%.90s",name);of=fopen(plat_path(part),"wb");if(!of){reply(500,"text/plain","the SD card can't be written");return;}if(sbuf)setvbuf(of,(char*)sbuf,_IOFBF,SBUF);snprintf(wi.name,sizeof wi.name,"%s",shown);
	left=total=len;wi.total=wi.left=len;rn_=0;rt_=last_in=plat_time();wifi_part=0;if(extra>left)extra=left;if(extra>0){if(fwrite(e,1,extra,of)!=(size_t)extra){reply(500,"text/plain","the SD card is full");return;}left-=extra;}}
static void finish(void){bool ok=!ferror(of);ok&=!fclose(of);of=NULL;char a[400];snprintf(a,sizeof a,"%s",plat_path(part));if(ok){if(ext_is(dest,"jpg jpeg png webp srt vtt"))remove(plat_path(dest));ok=!rename(a,plat_path(dest));}if(!ok)remove(a);if(ok){wifi_got++;{int n=wi.nlog<5?wi.nlog:4;memmove(wi.log[1],wi.log[0],n*sizeof wi.log[0]);snprintf(wi.log[0],sizeof wi.log[0],"%.60s",shown);wi.nlog=n+1;}{u64 r,t;if(plat_space(&r,&t))wi.room=r;}last_in=plat_time();snprintf(wifi_msg,sizeof wifi_msg,"Added %.90s (%d so far)",shown,wifi_got);{const char*b=strrchr(dest,'/');reply(200,"text/plain",b?b+1:dest);}}else{snprintf(wifi_msg,sizeof wifi_msg,"Couldn't save %.90s",shown);reply(500,"text/plain","the SD card is full");}}
static bool step(void){ // false when there was nothing to do
	if(cs<0){cs=accept(ls,NULL,NULL);if(cs<0)return false;fcntl(cs,F_SETFL,fcntl(cs,F_GETFL,0)|O_NONBLOCK);hn=0;seen=plat_time();return true;}
	if(plat_time()-seen>20){if(of)snprintf(wifi_msg,sizeof wifi_msg,"%.90s was cut off",shown);drop_client();return true;}
	if(!of){int r=recv(cs,hdr+hn,sizeof hdr-1-hn,0);if(r==0){drop_client();return true;}if(r<0){if(errno!=EAGAIN&&errno!=EWOULDBLOCK)drop_client();return false;}hn+=r;hdr[hn]=0;seen=plat_time();if(strstr(hdr,"\r\n\r\n")){begin();if(of&&!left)finish();}else if(hn>=(int)sizeof hdr-1)reply(431,"text/plain","too long");return true;}
	int r=recv(cs,buf,left<BUFN?left:BUFN,0);if(r==0){drop_client();snprintf(wifi_msg,sizeof wifi_msg,"%.90s was cut off",shown);return true;}if(r<0){if(errno!=EAGAIN&&errno!=EWOULDBLOCK){drop_client();snprintf(wifi_msg,sizeof wifi_msg,"%.90s was cut off",shown);}return false;}
	double t=plat_time();seen=last_in=t;if(fwrite(buf,1,r,of)!=(size_t)r){snprintf(wifi_msg,sizeof wifi_msg,"The SD card is full");reply(500,"text/plain","the SD card is full");return true;}
	left-=r;wi.left=left;wifi_part=1-(float)left/total;rn_+=r;if(t-rt_>=1){float now=rn_/(t-rt_);wi.rate=wi.rate>0?wi.rate*.6f+now*.4f:now;rn_=0;rt_=t;}
	if(!left)finish();else if(wifi_part>=0){static double told;if(t-told>.1){told=t;snprintf(wifi_msg,sizeof wifi_msg,"%d%%  %.90s",(int)(100.0*(total-left)/total),shown);}}return true;}
static void serve(void){while(!quit)if(!step()){
#ifdef __3DS__
	svcSleepThread(of?1000000:8000000);
#else
	usleep(of?500:5000);
#endif
}}
