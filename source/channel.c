// Channels: named playlists of videos, movies and songs. Entries are remembered by file, so one that is
// missing (or hidden with the built-in media) comes back when its file does.
#include "app.h"
Channel*chans;int nchans,ch_on=-1;
#define CHF DATA_DIR"/channels.txt"
static void clean(char*o,int n,const char*s){int k=0;while(*s==' ')s++;for(;*s&&k<n-1;s++)if((u8)*s>=32)o[k++]=*s;while(k&&((u8)o[k-1]&0xc0)==0x80&&*s)k--;if(*s&&k&&(u8)o[k-1]>=0xc0)k--;while(k&&o[k-1]==' ')k--;o[k]=0;}
void ch_load(void){
	if(!chans)chans=calloc(CH_MAX,sizeof(Channel));nchans=0;if(!chans)return;FILE*f=fopen(plat_path(CHF),"r");if(!f)f=fopen(plat_path(DATA_DIR"/channels.bak"),"r");if(!f)return;char l[400];Channel*c=NULL;
	while(fgets(l,sizeof l,f)){l[strcspn(l,"\r\n")]=0;unsigned h;if(!strncmp(l,"channel ",8)){c=nchans<CH_MAX?&chans[nchans++]:NULL;if(c){memset(c,0,sizeof*c);clean(c->name,sizeof c->name,l+8);if(!c->name[0])strcpy(c->name,"Channel");}}
		else if(c&&sscanf(l,"at %u",&h)==1)c->cur=h<CH_ITEMS?h:0;else if(c&&c->n<CH_ITEMS&&sscanf(l,"item %x",&h)==1)c->id[c->n++]=h;}
	fclose(f);}
void ch_save(void){FILE*f=fopen(plat_path(DATA_DIR"/channels.new"),"w");if(!f)return;for(int i=0;i<nchans;i++){Channel*c=&chans[i];fprintf(f,"channel %s\nat %d\n",c->name,c->cur);for(int k=0;k<c->n;k++){Item*it=lib_find(c->id[k]);fprintf(f,"item %08x %s\n",(unsigned)c->id[k],it?it->title:"");}}
	bool ok=!ferror(f);ok&=!fclose(f);if(!ok)return;char a[256],b[256];snprintf(a,256,"%s",plat_path(CHF));snprintf(b,256,"%s",plat_path(DATA_DIR"/channels.bak"));remove(b);rename(a,b);snprintf(b,256,"%s",plat_path(DATA_DIR"/channels.new"));rename(b,a);}
static void see(Channel*c){c->nv=0;for(int k=0;k<c->n;k++)if(lib_find(c->id[k]))c->vis[c->nv++]=k;if(c->cur>=c->nv)c->cur=0;}
void ch_refresh(void){for(int i=0;i<nchans;i++)see(&chans[i]);}
int ch_new(const char*s){if(!chans||nchans>=CH_MAX)return -1;Channel*c=&chans[nchans];memset(c,0,sizeof*c);clean(c->name,sizeof c->name,s);if(!c->name[0])snprintf(c->name,sizeof c->name,"Channel %d",nchans+1);nchans++;ch_save();return nchans-1;}
void ch_rename(int c,const char*s){char b[40];clean(b,sizeof b,s);if(!b[0])return;strcpy(chans[c].name,b);ch_save();}
void ch_delete(int c){if(c<0||c>=nchans||nchans>CH_MAX)return;if(ch_on==c)ch_on=-1;else if(ch_on>c)ch_on--;memmove(&chans[c],&chans[c+1],(nchans-c-1)*sizeof(Channel));nchans--;ch_save();}
bool ch_has(int c,Item*it){for(int k=0;k<chans[c].n;k++)if(chans[c].id[k]==it->hash)return true;return false;}
Item*ch_item(int c,int r){if(c<0||c>=nchans||r<0||r>=chans[c].nv)return NULL;return lib_find(chans[c].id[chans[c].vis[r]]);}
static void cut(Channel*c,int k){if(k<0||k>=c->n)return;memmove(&c->id[k],&c->id[k+1],(c->n-k-1)*sizeof(u32));c->n--;}
void ch_remove(int i,int r){Channel*c=&chans[i];if(r<0||r>=c->nv)return;cut(c,c->vis[r]);if(r<c->cur)c->cur--;see(c);ch_save();}
void ch_up(int i,int r){Channel*c=&chans[i];if(r<1||r>=c->nv)return;int a=c->vis[r-1],b=c->vis[r];u32 t=c->id[a];c->id[a]=c->id[b];c->id[b]=t;if(c->cur==r)c->cur=r-1;else if(c->cur==r-1)c->cur=r;ch_save();}
bool ch_toggle(int i,Item*it){Channel*c=&chans[i];for(int r=0;r<c->nv;r++)if(c->id[c->vis[r]]==it->hash){ch_remove(i,r);return true;}if(c->n>=CH_ITEMS)return false;c->id[c->n++]=it->hash;see(c);ch_save();return true;}
// Shuffle: everything once, in a random order, before anything comes again. "Previous" walks back the way it came.
static u32 past[640];static int np,at,where=-1;static u32 rnd(void){static u32 x;x^=(u32)(plat_time()*1e6)+0x9e3779b9;x^=x<<13;x^=x>>17;x^=x<<5;return x>>3;}
void shuf_from(void){int key=ch_on>=0?100+ch_on:pl.it?pl.it->kind:K_MUSIC;if(key!=where||!np||(pl.it&&past[at]!=pl.it->hash)){where=key;np=at=0;if(pl.it)past[np++]=pl.it->hash;}} // call before the first step
Item*shuf_step(int d,bool wrap,int*row){
	int k=pl.it?pl.it->kind:K_MUSIC,n=ch_on>=0?chans[ch_on].nv:kcount[k];
	#define GET(i) (ch_on>=0?ch_item(ch_on,i):lib_get(k,i))
	for(;;){
		if(d<0){if(at<=0)return NULL;at--;}
		else if(at+1<np)at++;
		else{ // something not heard yet
			int left=0;for(int r=0;r<2;r++){left=0;for(int i=0;i<n;i++){Item*t=GET(i);bool was=!t;for(int j=0;j<np&&!was;j++)was=past[j]==t->hash;left+=!was;}if(left||!wrap)break;if(np){past[0]=past[at];np=1;at=0;}} // a new round
			if(!left)return NULL;int w=rnd()%left;Item*p=NULL;for(int i=0;i<n&&!p;i++){Item*t=GET(i);bool was=!t;for(int j=0;j<np&&!was;j++)was=past[j]==t->hash;if(!was&&!w--)p=t;}
			if(np==640){memmove(past,past+1,sizeof past-4);np--;}past[np++]=p->hash;at=np-1;}
		for(int i=0;i<n;i++){Item*t=GET(i);if(t&&t->hash==past[at]){*row=i;return t;}}} // one that has gone is passed over
	#undef GET
}
// playing
bool ch_play(int i,int r){Channel*c=&chans[i];Item*it=ch_item(i,r);if(!it)return false;if(!player_open(it))return false;ch_on=i;c->cur=r;ch_save();return true;}
bool ch_step(int d){int i=ch_on;if(i<0||i>=nchans||!chans[i].nv)return false;Channel*c=&chans[i];int r=c->cur;bool v=pl.video;if(save.shuffle)shuf_from();for(int t=0;t<c->nv;t++){if(save.shuffle){if(!shuf_step(d,true,&r)){if(d>0)break;player_seek(0);return true;}}else r=(r+d+c->nv)%c->nv;if(ch_play(i,r)){if(pl.video!=v&&vw.st==(v?1:2)){vw.full=false;room_go(pl.video?1:2);vw.tzoom=pl.video?1:0;}return true;}}ch_on=-1;return false;}
