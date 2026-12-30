// The storage screen: how full the SD card is, what your own files take, and deleting them
#include "app.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>
#include <unistd.h>
typedef struct{char path[256],title[96];u8 kind;u32 color;u64 size;bool on,dir;}File;
static File*fl;static int nf,at;static u64 mine;static int goal,gone,failed,tries;static double t0;static bool ready;
int store_n(void){return nf;}bool store_ready(void){return ready;}u64 store_mine(void){return mine;}bool store_busy(void){return goal>0;}
const char*store_row(int i,int*kind,u64*size,bool*on){*kind=fl[i].kind;*size=fl[i].size;*on=fl[i].on;return fl[i].title;}
void store_mark(int i){fl[i].on^=1;}
void store_none(void){for(int i=0;i<nf;i++)fl[i].on=false;}
int store_marked(u64*size){int n=0;*size=0;for(int i=0;i<nf;i++)if(fl[i].on){n++;*size+=fl[i].size;}return n;}
void store_progress(int*done,int*all){*done=gone+failed;*all=goal;}
void size_text(char*b,int n,u64 v){double m=v/1048576.;if(m>=1024)snprintf(b,n,"%.1f GB",m/1024);else if(m>=10)snprintf(b,n,"%.0f MB",m);else if(m>=.1)snprintf(b,n,"%.1f MB",m);else snprintf(b,n,"%d KB",(int)((v+1023)/1024));}
void store_close(void){free(fl);fl=NULL;nf=at=0;mine=0;ready=false;goal=0;}
void store_open(void){store_close();int n=0;for(int i=0;i<nitems;i++)n+=!items[i].example;ready=!n;if(!n)return;fl=calloc(n,sizeof*fl);if(!fl){ready=true;return;}
	for(int i=0;i<nitems;i++)if(!items[i].example){File*f=&fl[nf++];snprintf(f->path,sizeof f->path,"%s",items[i].path);snprintf(f->title,sizeof f->title,"%s",items[i].title);f->kind=items[i].kind;}}
static const char PICS[]="jpg jpeg png webp";
static void measure(File*f){struct stat s;if(stat(plat_path(f->path),&s))return;if(!S_ISDIR(s.st_mode)){f->size=s.st_size;return;}
	f->dir=true;DIR*d=opendir(plat_path(f->path));struct dirent*e;if(!d)return;while((e=readdir(d))){char p[520];snprintf(p,sizeof p,"%s/%s",f->path,e->d_name);if(ext_is(e->d_name,PICS)&&!stat(plat_path(p),&s))f->size+=s.st_size;}closedir(d);}
static int big(const void*a,const void*b){const File*x=a,*y=b;return x->size<y->size?1:x->size>y->size?-1:strcasecmp(x->title,y->title);}
// what goes with a file: subtitles of a video ("Film.srt", "Film.en.srt"), the cover picture of a book
static void sidecars(File*f){
	if(f->dir||!(IS_VID(f->kind)||f->kind==K_BOOK))return;char dir[256];snprintf(dir,sizeof dir,"%s",f->path);char*b=strrchr(dir,'/');if(!b)return;*b++=0;char*e=strrchr(b,'.');if(!e)return;*e=0;size_t n=strlen(b);
	for(int i=0;i<nf;i++){const char*q=fl[i].path;size_t m=e-dir;if(&fl[i]!=f&&!strncmp(q,f->path,m)&&q[m]=='.'&&!strchr(q+m+1,'.'))return;} // another file has the same name, so they may be its own
	char hit[12][300];int k=0;DIR*d=opendir(plat_path(dir));struct dirent*x;if(!d)return;while((x=readdir(d))&&k<12){const char*s=x->d_name;if(strncasecmp(s,b,n)||s[n]!='.')continue;const char*r=strchr(s+n+1,'.');bool ok=f->kind==K_BOOK?!r&&ext_is(s,PICS):ext_is(s,"srt vtt")&&(!r||(r-(s+n+1)<=8&&!strchr(r+1,'.')));if(ok)snprintf(hit[k++],300,"%s/%.200s",dir,s);}closedir(d);
	while(k--)remove(plat_path(hit[k]));}
static bool erase(File*f){
	if(strncmp(f->path,DATA_DIR"/",sizeof DATA_DIR))return false; // only ever inside the app's own folder
	if(f->dir){for(int more=1;more;){more=0;DIR*d=opendir(plat_path(f->path));struct dirent*e;char p[520]="";if(!d)return false;while((e=readdir(d)))if(ext_is(e->d_name,PICS)){snprintf(p,sizeof p,"%s/%s",f->path,e->d_name);more=1;break;}closedir(d);if(more&&remove(plat_path(p)))return false;}rmdir(plat_path(f->path));return true;} // anything that isn't a picture stays, and so does its folder
	if(remove(plat_path(f->path)))return false;sidecars(f);return true;}
void store_delete(void){u64 z;goal=store_marked(&z);gone=failed=tries=0;if(!goal)return;reader_close();player_close();ch_on=-1;t0=plat_time();}
// a little at a time, so that the screen keeps moving; true when a deletion has just finished
bool store_tick(int*n,int*bad){
	if(!ready&&fl){double t=plat_time();do{measure(&fl[at]);mine+=fl[at].size;at++;}while(at<nf&&plat_time()-t<.008);if(at==nf){qsort(fl,nf,sizeof*fl,big);ready=true;}return false;}
	if(!goal)return false;if(tries&&plat_time()<t0)return false;
	for(int i=0;i<nf;i++)if(fl[i].on){if(erase(&fl[i])){fl[i].on=false;gone++;tries=0;}else if(++tries>20){fl[i].on=false;failed++;tries=0;}else t0=plat_time()+.1;return false;} // it may still be open for a moment
	*n=gone;*bad=failed;goal=0;return true;}
