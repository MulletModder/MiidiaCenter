// The library: finds media on the SD card and in the built-in examples, and remembers progress
#include "app.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>
#define MAXI 1200
Item *items; int nitems; int kidx[K_N][512], kcount[K_N], kbad[K_N]; struct Save save={.room=-1};
const char *kind_dir[K_N]={"books","comics","videos","music","movies"};
static const char *exts[K_N]={"txt md epub docx pdf html htm fb2 odt rtf log csv","cbz zip pdf","mp4 m4v mov 3gp","mp3 m4a aac ogg opus flac wav mp4","mp4 m4v mov 3gp"};
bool ext_is(const char*n,const char*l){const char*e=strrchr(n,'.');if(!e)return false;e++;size_t k=strlen(e);if(!k)return false;while(*l){size_t m=strcspn(l," ");if(m==k&&!strncasecmp(l,e,k))return true;l+=m;while(*l==' ')l++;}return false;}
static u32 hash(const char*s){u32 h=2166136261u;while(*s)h=(h^(u8)*s++)*16777619u;return h;}
static const u32 spine[]={0x8C2F2B,0x1F5A5C,0x27376B,0xC4892B,0x5B3A6E,0x3F6B3A,0xB3552F,0x6B2540,0x2E6F8E,0x7A6A3A,0x394150,0xA83E57};
void hue_color(Item*it){it->color=HEX(spine[(it->hash>>7)%12]);}
static int rootn;u32 lib_hash(int k,const char*rel){char b[300];snprintf(b,sizeof b,"%d/%s",k,rel);return hash(b);}
static void add(const char*dir,const char*name,int kind,bool ex){
	if(nitems>=MAXI||kcount[kind]>=512||strlen(dir)+strlen(name)>250)return; Item*it=&items[nitems]; memset(it,0,sizeof*it);
	snprintf(it->path,sizeof it->path,"%s/%s",dir,name); it->kind=kind; it->example=ex; it->oldh=lib_hash(kind,name); it->hash=lib_hash(kind,it->path+rootn);
	snprintf(it->title,sizeof it->title,"%.94s",name); char*e=strrchr(it->title,'.'); if(e&&e!=it->title&&strlen(e)<7)*e=0; for(char*p=it->title;*p;p++)if(*p=='_')*p=' ';
	size_t L=strlen(it->title); while(L&&((u8)it->title[L-1]&0xc0)==0x80&&strlen(name)>94)it->title[--L]=0;
	hue_color(it); nitems++; kcount[kind]++;
}
static int cmp(const void*a,const void*b){const Item*x=a,*y=b;if(x->kind!=y->kind)return x->kind-y->kind;if(x->example!=y->example)return x->example-y->example;return strcasecmp(x->title,y->title);}
static void scan(const char*dir,int kind,bool ex,int depth){
	DIR*d=opendir(plat_path(dir)); if(!d)return; struct dirent*e;
	while((e=readdir(d))){ if(e->d_name[0]=='.')continue; char p[300]; snprintf(p,sizeof p,"%s/%s",dir,e->d_name); struct stat s; bool isd=e->d_type==DT_DIR||(e->d_type==DT_UNKNOWN&&!stat(plat_path(p),&s)&&S_ISDIR(s.st_mode));
		if(isd){ if(kind==K_COMIC){ // a folder of pictures is a comic too
				DIR*q=opendir(plat_path(p)); struct dirent*f; bool pic=false; if(q){while((f=readdir(q)))if(ext_is(f->d_name,"jpg jpeg png webp")){pic=true;break;}closedir(q);} if(pic){add(dir,e->d_name,kind,ex);continue;} }
			if(depth<3)scan(p,kind,ex,depth+1); }
		else if(ext_is(e->d_name,exts[kind]))add(dir,e->d_name,kind,ex); }
	closedir(d);
}
void lib_dirs(void){
	mkdir(plat_path("sdmc:/3ds"),0777); {struct stat s;char o[256];snprintf(o,sizeof o,"%s",plat_path(OLD_DIR));if(stat(plat_path(DATA_DIR),&s)&&!stat(o,&s))rename(o,plat_path(DATA_DIR));}mkdir(plat_path(DATA_DIR),0777); char p[128]; for(int k=0;k<K_N;k++){snprintf(p,sizeof p,DATA_DIR"/%s",kind_dir[k]);mkdir(plat_path(p),0777);}}
void lib_scan(void){
	bool first=!items; if(first){items=calloc(MAXI,sizeof(Item)); save=(struct Save){.fsize=1,.examples=1,.vol=100,.loop=1,.sun=1,.subs=1,.subsize=1,.lid=1};}
	for(int i=0;i<nitems;i++)if(items[i].cover)tex_free(items[i].cover);
	lib_dirs(); char p[128];
	nitems=0; memset(kcount,0,sizeof kcount);memset(kbad,0,sizeof kbad);
	FILE*f=fopen(plat_path(DATA_DIR"/state.txt"),"r"); if(!f)f=fopen(plat_path(DATA_DIR"/state.bak"),"r"); char l[256];
	if(f&&first)while(fgets(l,sizeof l,f)){int v;char k[32];if(sscanf(l,"set %31s %d",k,&v)==2){
		#define S(n) if(!strcmp(k,#n))save.n=v;
		S(books)S(comics)S(fsize)S(examples)S(hi_stack)S(hi_worm)S(loop)S(sun)S(subs)S(subsize)S(lid)S(hi_brick)S(hi_inv)S(hi_pool)S(room)S(flat)S(slow)S(plain)S(vfull)S(meter)S(shuffle)S(pages)}}
	save.fsize=CLAMP(save.fsize,0,2);save.books=CLAMP(save.books,0,99999);save.comics=CLAMP(save.comics,0,99999);
	for(int k=0;k<K_N;k++){ snprintf(p,sizeof p,DATA_DIR"/%s",kind_dir[k]); rootn=strlen(p)+1; scan(p,k,false,0); if(save.examples){snprintf(p,sizeof p,"romfs:/media/%s",kind_dir[k]);rootn=strlen(p)+1;scan(p,k,true,0);} }
	qsort(items,nitems,sizeof(Item),cmp); int c[K_N]={0}; for(int i=0;i<nitems;i++)kidx[items[i].kind][c[items[i].kind]++]=i;
	if(f){rewind(f);while(fgets(l,sizeof l,f)){unsigned h;int a,b,d;if(sscanf(l,"item %x %d %d %d",&h,&a,&b,&d)==4)for(int i=0;i<nitems;i++)if(items[i].hash==h||items[i].oldh==h){items[i].pos=a<0?0:a;items[i].total=b;items[i].done=d;}}fclose(f);}
	for(int k=0;k<K_N;k++)sel[k]=CLAMP(sel[k],0,kcount[k]?kcount[k]-1:0);
	if(first)ch_load();ch_refresh();
}
void lib_save(void){
	FILE*f=fopen(plat_path(DATA_DIR"/state.new"),"w"); if(!f)return;
	#define W(n) fprintf(f,"set " #n " %d\n",save.n);
	W(books)W(comics)W(fsize)W(examples)W(hi_stack)W(hi_worm)W(loop)W(sun)W(subs)W(subsize)W(lid)W(hi_brick)W(hi_inv)W(hi_pool)W(room)W(flat)W(slow)W(plain)W(vfull)W(meter)W(shuffle)W(pages)
	for(int i=0;i<nitems;i++)if(items[i].pos||items[i].done||items[i].total)fprintf(f,"item %08x %d %d %d\n",(unsigned)items[i].hash,items[i].pos,items[i].total,items[i].done);
	bool ok=!ferror(f); ok&=!fclose(f); if(!ok)return;
	remove(plat_path(DATA_DIR"/state.bak")); char a[256],b[256]; snprintf(a,256,"%s",plat_path(DATA_DIR"/state.txt")); snprintf(b,256,"%s",plat_path(DATA_DIR"/state.bak")); rename(a,b); snprintf(b,256,"%s",plat_path(DATA_DIR"/state.new")); rename(b,a);
}
void lib_unreadable(Item*it){int k=it->kind,n=kcount[k],at=-1;it->readable=2;Item*cur=lib_get(k,sel[k]);for(int i=0;i<n;i++)if(&items[kidx[k][i]]==it)at=i;if(at<0||at>=n-kbad[k])return;int id=kidx[k][at];memmove(&kidx[k][at],&kidx[k][at+1],(n-at-1)*sizeof(int));kidx[k][n-1]=id;kbad[k]++;for(int i=0;i<n;i++)if(lib_get(k,i)==cur)sel[k]=i;if(cur==it)sel[k]=CLAMP(at,0,n-1);}
Item *lib_get(int k,int i){return i>=0&&i<kcount[k]?&items[kidx[k][i]]:NULL;}
Item *lib_find(u32 h){for(int i=0;i<nitems;i++)if(items[i].hash==h)return &items[i];return NULL;}
