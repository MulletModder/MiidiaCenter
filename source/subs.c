// Subtitles: .srt and .vtt files next to the video, and text tracks inside an MP4
#include "app.h"
#include <dirent.h>
#include <strings.h>
#include <ctype.h>
#define TR 8
#define LIVE 4000
typedef struct{int a,b;char*t;}Cue; // milliseconds
static struct Track{char name[24];int stream;Cue*c;_Atomic int n;}tk[TR];static int nt,cur;
static char*tidy(const char*s,size_t n){ // tags out, entities in, line breaks kept
	char*o=malloc(n+1);if(!o)return NULL;size_t k=0;for(size_t i=0;i<n&&s[i];){char c=s[i];
		if(c=='<'&&i+1<n&&(isalpha((u8)s[i+1])||s[i+1]=='/'||isdigit((u8)s[i+1]))){const char*e=memchr(s+i,'>',n-i);if(e){i=e-s+1;continue;}}
		if(c=='{'&&i+1<n&&s[i+1]=='\\'){const char*e=memchr(s+i,'}',n-i);if(e){i=e-s+1;continue;}}
		if(c=='\\'&&i+1<n&&(s[i+1]=='N'||s[i+1]=='n')){o[k++]='\n';i+=2;continue;}
		if(c=='&'){static const char*E[]={"&amp;","&lt;","&gt;","&nbsp;","&quot;","&#39;","&lrm;","&rlm;"},*R[]={"&","<",">"," ","\"","'","",""};int j;for(j=0;j<8;j++)if(n-i>=strlen(E[j])&&!strncmp(s+i,E[j],strlen(E[j])))break;if(j<8){if(R[j][0])o[k++]=R[j][0];i+=strlen(E[j]);continue;}}
		if(c=='\r'){i++;continue;}if(c=='\n'&&(!k||o[k-1]=='\n')){i++;continue;}o[k++]=c=='\t'?' ':c;i++;}
	while(k&&(o[k-1]=='\n'||o[k-1]==' '))k--;o[k]=0;if(!k){free(o);return NULL;}return o;}
static bool stamp(const char**p,int*ms){const char*s=*p;while(*s==' '||*s=='\t')s++;int v[3],n=0;while(n<3&&isdigit((u8)*s)){v[n++]=(int)strtol(s,(char**)&s,10);if(*s!=':')break;s++;}if(n<2)return false;int f=0;if(*s==','||*s=='.'){s++;for(int k=100;isdigit((u8)*s);s++,k/=10)f+=(*s-'0')*k;}int h=n==3?v[0]:0,m=n==3?v[1]:v[0],q=n==3?v[2]:v[1];if(h>99||h<0||m<0||q<0||m>9999||q>9999)return false;*ms=((h*60+m)*60+q)*1000+f;*p=s;return true;}
static void parse(struct Track*t,const char*s){int cap=0,n=0;Cue*c=NULL;
	while(*s){const char*e=strchr(s,'\n');if(!e)e=s+strlen(s);const char*a=s;const char*ar=strstr(s,"-->");int x,y;
		if(ar&&ar<e&&stamp(&a,&x)&&(a=ar+3,stamp(&a,&y))){s=*e?e+1:e;const char*q=s;while(*q){const char*f=strchr(q,'\n');if(!f)f=q+strlen(q);bool blank=true;for(const char*z=q;z<f;z++)if(!isspace((u8)*z))blank=false;if(blank)break;q=*f?f+1:f;}
			char*o=q>s&&y>x?tidy(s,q-s):NULL;if(o){if(n==cap){int nc=cap?cap*2:256;Cue*r=realloc(c,nc*sizeof(Cue));if(!r){free(o);break;}c=r;cap=nc;}c[n++]=(Cue){x,y,o};}s=q;}
		else s=*e?e+1:e;}
	t->c=c;t->n=n;}
void subs_close(void){for(int i=0;i<nt;i++){for(int k=0;k<tk[i].n;k++)free(tk[i].c[k].t);free(tk[i].c);}memset(tk,0,sizeof tk);nt=0;cur=0;}
void subs_open(const char*video){ // "Film.srt" and "Film.en.srt" both belong to "Film.mp4"
	subs_close();char dir[256],stem[256];snprintf(dir,sizeof dir,"%s",video);char*b=strrchr(dir,'/');if(!b)return;*b=0;snprintf(stem,sizeof stem,"%s",b+1);char*d=strrchr(stem,'.');if(d)*d=0;size_t L=strlen(stem);
	DIR*q=opendir(plat_path(dir));if(!q)return;struct dirent*e;while((e=readdir(q))&&nt<TR){if(e->d_name[0]=='.'||strncasecmp(e->d_name,stem,L)||e->d_name[L]!='.'||!ext_is(e->d_name,"srt vtt"))continue;
		char p[520];snprintf(p,sizeof p,"%s/%s",dir,e->d_name);size_t n;char*t=text_file(p,2u<<20,&n);if(!t)continue;parse(&tk[nt],t);free(t);if(!tk[nt].n)continue;const char*x=e->d_name+L+1,*y=strrchr(e->d_name,'.');if(y>x)snprintf(tk[nt].name,sizeof tk[nt].name,"%.*s",(int)fmin(y-x,23),x);tk[nt++].stream=-1;}
	closedir(q);
	for(int i=1;i<nt;i++)for(int k=i;k&&strcasecmp(tk[k].name,tk[k-1].name)<0;k--){struct Track s;memcpy(&s,&tk[k],sizeof s);memcpy(&tk[k],&tk[k-1],sizeof s);memcpy(&tk[k-1],&s,sizeof s);}}
void subs_track(int stream,const char*lang){if(nt>=TR)return;Cue*c=malloc(LIVE*sizeof(Cue));if(!c)return;tk[nt].c=c;tk[nt].n=0;tk[nt].stream=stream;snprintf(tk[nt].name,sizeof tk[nt].name,"%s",lang&&strcmp(lang,"und")?lang:"");nt++;}
// runs on the decoding thread. Entries are only ever added, so the drawing side can read without waiting.
void subs_packet(int stream,double t,double len,const u8*d,size_t n){for(int i=0;i<nt;i++)if(tk[i].stream==stream){if(n<3)return;size_t k=d[0]<<8|d[1];if(k>n-2)k=n-2;int a=(int)(t*1000);int m=tk[i].n;if(m>=LIVE)return;for(int j=0;j<m;j++)if(tk[i].c[j].a==a)return;char*o=tidy((const char*)d+2,k);if(!o)return;tk[i].c[m]=(Cue){a,a+(int)(len*1000),o};__sync_synchronize();tk[i].n=m+1;return;}}
const char*subs_at(double t){static char b[600];if(!save.subs||cur>=nt)return NULL;int ms=(int)(t*1000),n=tk[cur].n;b[0]=0;int k=0;for(int i=0;i<n&&k<3;i++){Cue*c=&tk[cur].c[i];if(ms>=c->a&&ms<c->b){size_t L=strlen(b);snprintf(b+L,sizeof b-L,"%s%s",L?"\n":"",c->t);k++;}}return b[0]?b:NULL;}
int subs_count(void){return nt;}int subs_cur(void){return save.subs&&cur<nt?cur:-1;}
const char*subs_name(void){static char b[64];int c=subs_cur();if(c<0)return "Subtitles off";if(nt==1||!tk[c].name[0])snprintf(b,sizeof b,nt==1?"Subtitles on":"Subtitles %d of %d",c+1,nt);else snprintf(b,sizeof b,"Subtitles: %s",tk[c].name);return b;}
void subs_next(void){if(!nt)return;if(!save.subs){save.subs=1;cur=0;}else if(cur+1<nt)cur++;else{save.subs=0;cur=0;}}
