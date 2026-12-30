#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
// Documents: zip reading, and text out of txt, md, html, epub, docx, odt, fb2 and rtf
#include "app.h"
#include <zlib.h>
#include <strings.h>
#include <ctype.h>
typedef struct {char*name;u32 off,csz,usz;u16 method,flags;} ZE; struct Zip{FILE*f;ZE*e;int n;};
static u32 L4(const u8*p){return p[0]|p[1]<<8|p[2]<<16|(u32)p[3]<<24;} static u32 L2(const u8*p){return p[0]|p[1]<<8;}
Zip*zip_open(const char*path){
	FILE*f=fopen(plat_path(path),"rb");if(!f)return NULL; fseek(f,0,SEEK_END);long sz=ftell(f);long k=sz<66000?sz:66000;u8*b=malloc(k);Zip*z=NULL;if(!b)goto bad;fseek(f,sz-k,SEEK_SET);if(fread(b,1,k,f)!=(size_t)k)goto bad;
	long i=k-22;while(i>=0&&L4(b+i)!=0x06054b50)i--;if(i<0)goto bad;int n=L2(b+i+10);u32 cs=L4(b+i+12),co=L4(b+i+16);free(b);b=NULL;if(!n||cs>8u<<20||(long)co>sz||(long)cs>sz-(long)co)goto bad;
	b=malloc(cs);if(!b)goto bad;fseek(f,co,SEEK_SET);if(fread(b,1,cs,f)!=cs)goto bad;z=calloc(1,sizeof*z);z->f=f;z->e=calloc(n,sizeof(ZE));u32 p=0;
	while(z->n<n&&p+46<=cs&&L4(b+p)==0x02014b50){u32 nl=L2(b+p+28),t=nl+L2(b+p+30)+L2(b+p+32);if(p+46+nl>cs)break;ZE*e=&z->e[z->n++];e->flags=L2(b+p+8);e->method=L2(b+p+10);e->csz=L4(b+p+20);e->usz=L4(b+p+24);e->off=L4(b+p+42);e->name=malloc(nl+1);memcpy(e->name,b+p+46,nl);e->name[nl]=0;p+=46+t;}
	free(b);return z; bad:free(b);fclose(f);return NULL;}
void zip_close(Zip*z){if(!z)return;for(int i=0;i<z->n;i++)free(z->e[i].name);free(z->e);fclose(z->f);free(z);}
int zip_count(Zip*z){return z->n;}const char*zip_name(Zip*z,int i){return z->e[i].name;}
int zip_find(Zip*z,const char*n){for(int i=0;i<z->n;i++)if(!strcmp(z->e[i].name,n))return i;for(int i=0;i<z->n;i++)if(!strcasecmp(z->e[i].name,n))return i;return -1;}
u8*zip_read(Zip*z,int i,size_t*n,size_t max){
	if(i<0||i>=z->n)return NULL;ZE*e=&z->e[i];if(e->usz>max||e->csz>max||(e->flags&1)||(e->method!=0&&e->method!=8))return NULL;u8 h[30];fseek(z->f,e->off,SEEK_SET);if(fread(h,1,30,z->f)!=30||L4(h)!=0x04034b50)return NULL;fseek(z->f,L2(h+26)+L2(h+28),SEEK_CUR);
	u8*o=malloc((size_t)e->usz+1);if(!o)return NULL;if(e->method==0){if(e->csz!=e->usz||fread(o,1,e->usz,z->f)!=e->usz){free(o);return NULL;}}
	else{ u8*in=malloc(16384);if(!in){free(o);return NULL;} z_stream s={0};if(inflateInit2(&s,-15)!=Z_OK){free(o);free(in);return NULL;}s.next_out=o;s.avail_out=e->usz;u32 left=e->csz;int r=Z_OK;while(r==Z_OK){if(!s.avail_in&&left){u32 k=left<16384?left:16384;if(fread(in,1,k,z->f)!=k)break;left-=k;s.next_in=in;s.avail_in=k;}r=inflate(&s,Z_NO_FLUSH);if(r==Z_BUF_ERROR&&!left)break;}bool ok=s.total_out==e->usz;inflateEnd(&s);free(in);if(!ok){free(o);return NULL;}}
	o[e->usz]=0;*n=e->usz;return o;}
// ---- growing text buffer that collapses white space
typedef struct{char*b;size_t n,cap;bool sp,bol,fail;} SB;
#define TMAX (6u<<20)
static void raw(SB*s,const char*p,size_t k){if(s->fail||s->n+k+2>TMAX){return;}if(s->n+k+2>s->cap){size_t c=(s->n+k)*3/2+4096;char*q=realloc(s->b,c);if(!q){s->fail=true;return;}s->b=q;s->cap=c;}memcpy(s->b+s->n,p,k);s->n+=k;}
static void ch(SB*s,u32 c){char o[4];int n;if(c<0x80){o[0]=c;n=1;}else if(c<0x800){o[0]=0xc0|c>>6;o[1]=0x80|(c&63);n=2;}else if(c<0x10000){o[0]=0xe0|c>>12;o[1]=0x80|(c>>6&63);o[2]=0x80|(c&63);n=3;}else{o[0]=0xf0|(c>>18&7);o[1]=0x80|(c>>12&63);o[2]=0x80|(c>>6&63);o[3]=0x80|(c&63);n=4;}if(s->sp&&!s->bol)raw(s," ",1);s->sp=false;s->bol=false;raw(s,o,n);}
static void nl(SB*s){if(!s->bol&&s->n)raw(s,"\n",1);s->bol=true;s->sp=false;}
static u32 cp1252(u8 c){static const u16 t[32]={0x20ac,0x81,0x201a,0x192,0x201e,0x2026,0x2020,0x2021,0x2c6,0x2030,0x160,0x2039,0x152,0x8d,0x17d,0x8f,0x90,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,0x2dc,0x2122,0x161,0x203a,0x153,0x9d,0x17e,0x178};return c>=0x80&&c<0xa0?t[c-0x80]:c;}
static bool is_utf8(const u8*d,size_t n){size_t i=0;while(i<n){u8 c=d[i++];int k=c<0x80?0:c<0xc2?-1:c<0xe0?1:c<0xf0?2:c<0xf5?3:-1;if(k<0)return false;while(k--){if(i>=n)return true;if((d[i++]&0xc0)!=0x80)return false;}}return true;}
static char*to_utf8(u8*d,size_t*n){ // takes d
	if(*n>=2&&((d[0]==0xff&&d[1]==0xfe)||(d[0]==0xfe&&d[1]==0xff))){bool be=d[0]==0xfe;SB s={0};s.bol=false;for(size_t i=2;i+1<*n;i+=2){u32 c=be?d[i]<<8|d[i+1]:d[i]|d[i+1]<<8;if(c>=0xd800&&c<0xdc00&&i+3<*n){u32 e=be?d[i+2]<<8|d[i+3]:d[i+2]|d[i+3]<<8;c=0x10000+((c&0x3ff)<<10)+(e&0x3ff);i+=2;}ch(&s,c);}free(d);raw(&s,"",1);if(s.b&&s.n)s.n--;*n=s.n;return s.b;}
	if(*n>=3&&d[0]==0xef&&d[1]==0xbb&&d[2]==0xbf){memmove(d,d+3,*n-3);*n-=3;d[*n]=0;}
	if(is_utf8(d,*n))return(char*)d;SB s={0};for(size_t i=0;i<*n;i++)ch(&s,cp1252(d[i]));free(d);raw(&s,"",1);if(s.b&&s.n)s.n--;*n=s.n;return s.b;}
static u8*slurp(const char*path,size_t*n,size_t lim){FILE*f=fopen(plat_path(path),"rb");if(!f)return NULL;fseek(f,0,SEEK_END);long z=ftell(f);rewind(f);if(z<0||z>(long)lim)z=z<0?0:lim;u8*b=malloc(z+1);if(b){*n=fread(b,1,z,f);b[*n]=0;}fclose(f);return b;}
// plain text: hard-wrapped files are joined back into paragraphs
static void plain(SB*o,const char*s,size_t n,bool md){
	size_t i=0,lines=0,lens=0;while(i<n){size_t j=i;while(j<n&&s[j]!='\n')j++;if(j-i>30){lines++;lens+=j-i;}i=j+1;}bool wrapped=lines>20&&lens/lines<90;bool para=true;bool code=false;i=0;
	while(i<n){size_t j=i;while(j<n&&s[j]!='\n')j++;size_t a=i,b=j;while(b>a&&(u8)s[b-1]<=' ')b--;size_t lead=a;while(lead<b&&(s[lead]==' '||s[lead]=='\t'))lead++;
		if(md&&b-a>=3&&!strncmp(s+a,"```",3)){code=!code;nl(o);i=j+1;continue;}
		if(b==a){nl(o);para=true;i=j+1;continue;}
		int hd=0;size_t p=lead;if(md&&!code){while(p<b&&s[p]=='#')p++,hd++;if(hd&&p<b&&s[p]==' ')p++;else if(hd){p=lead;hd=0;}}
		bool item=md&&!hd&&p+1<b&&(s[p]=='-'||s[p]=='*'||s[p]=='+')&&s[p+1]==' ';
		if(!md&&para&&b-lead<60&&(!strncasecmp(s+lead,"chapter ",8)||!strncasecmp(s+lead,"act ",4)||!strncasecmp(s+lead,"book ",5)||!strncasecmp(s+lead,"volume ",7))&&(j+1>=n||s[j+1]=='\n'||s[j+1]=='\r'))hd=1;
		if(hd||item||code||!wrapped||lead-a>=4)nl(o);else if(!para)o->sp=true;
		if(hd){raw(o,"\x01",1);o->bol=false;}if(item){ch(o,0x2022);o->sp=true;p+=2;}
		const char*q=s+p,*e=s+b;while(q<e){if(md&&!code&&(*q=='*'||*q=='`'||(*q=='_'&&(q==s+p||q[-1]==' '||q+1==e||q[1]==' ')))){q++;continue;}if(md&&*q=='['){const char*c=memchr(q,']',e-q);if(c&&c+1<e&&c[1]=='('){const char*r=memchr(c,')',e-c);if(r){for(q++;q<c;)ch(o,utf8(&q));q=r+1;continue;}}}u32 c=utf8(&q);if(c==' '||c=='\t')o->sp=true;else if(c=='\f')nl(o);else if(c>=32)ch(o,c);}
		if(hd||code)nl(o);para=hd;i=j+1;}
	nl(o);}
static const struct{const char*n;u16 c;}ents[]={{"amp",'&'},{"lt",'<'},{"gt",'>'},{"quot",'"'},{"apos",'\''},{"nbsp",0xa0},{"mdash",0x2014},{"ndash",0x2013},{"hellip",0x2026},{"lsquo",0x2018},{"rsquo",0x2019},{"ldquo",0x201c},{"rdquo",0x201d},{"eacute",0xe9},{"egrave",0xe8},{"agrave",0xe0},{"ccedil",0xe7},{"uuml",0xfc},{"ouml",0xf6},{"auml",0xe4},{"copy",0xa9},{"bull",0x2022},{"deg",0xb0},{"pound",0xa3},{"shy",0xad},{"times",0xd7}};
static bool tagis(const char*t,size_t n,const char*l){while(*l){size_t m=strcspn(l," ");if(m==n&&!strncasecmp(t,l,n))return true;l+=m;while(*l==' ')l++;}return false;}
// html, xhtml, docx, odt and fb2 share one tag walker
static void markup(SB*o,const char*s,size_t n){
	const char*e=s+n;int skip=0;bool pre=false;bool wml=false;for(size_t i=0;i+6<n&&i<3000;i++)if(!strncmp(s+i,"<w:doc",6))wml=true;bool intext=!wml;int hd=0;
	while(s<e){
		if(*s=='<'){ if(e-s>4&&!strncmp(s,"<!--",4)){const char*c=strstr(s,"-->");s=c?c+3:e;continue;}
			const char*c=s+1;char q=0;while(c<e&&(q||*c!='>')){if(q){if(*c==q)q=0;}else if((*c=='"'||*c=='\'')&&c>s+1)q=*c;c++;}
			const char*t=s+1;bool cl=*t=='/';if(cl)t++;size_t k=0;while(t+k<c&&(isalnum((u8)t[k])||t[k]==':'||t[k]=='-'))k++;bool self=c>s&&c[-1]=='/';
			#define T(l) tagis(t,k,l)
			if(T("script style head title-info document-info publish-info binary description w:instrText w:delText office:font-face-decls office:automatic-styles")&&!self){skip+=cl?-1:1;if(skip<0)skip=0;}
			else if(!skip){
				if(wml&&T("w:t"))intext=!cl&&!self;
				else if(T("w:tab text:tab text:s"))o->sp=true;
				else if(T("br w:br text:line-break")){if(T("w:br")&&memmem(s,c-s,"\"page\"",6)){nl(o);}else nl(o);}
				else if(T("w:pStyle")&&(memmem(s,c-s,"Heading",7)||memmem(s,c-s,"heading",7)||memmem(s,c-s,"\"Title",6))){if(o->bol||!o->n){raw(o,"\x01",1);o->bol=false;}}
				else if(T("h1 h2 h3 h4 text:h title")){nl(o);if(!cl&&!self){hd=1;raw(o,"\x01",1);o->bol=false;}else hd=0;}
				else if(T("p div li tr section blockquote h5 h6 w:p text:p v subtitle dt dd table ul ol pre empty-line")){if(!hd)nl(o);else if(cl)o->sp=true;if(T("pre"))pre=!cl;if(T("li")&&!cl){ch(o,0x2022);o->sp=true;}}
				else if(T("td w:tc")&&cl)o->sp=true; }
			s=c<e?c+1:e;continue;}
		if(skip||!intext){s++;continue;}
		if(*s=='&'){const char*c=memchr(s,';',e-s<12?e-s:12);if(c){u32 v=0;if(s[1]=='#')v=s[2]=='x'||s[2]=='X'?strtoul(s+3,NULL,16):strtoul(s+2,NULL,10);else for(size_t i=0;i<sizeof ents/sizeof*ents;i++)if(strlen(ents[i].n)==(size_t)(c-s-1)&&!strncmp(ents[i].n,s+1,c-s-1))v=ents[i].c;if(v==0xa0)o->sp=true;else if(v>=32&&v<0x110000)ch(o,v);else if(!v){ch(o,'&');s++;continue;}s=c+1;continue;}}
		u32 c=utf8(&s);if(c=='\n'&&pre)nl(o);else if(c==' '||c=='\n'||c=='\t'||c=='\r'||c==0xa0)o->sp=true;else if(c>=32)ch(o,c);
	}nl(o);}
static void rtf(SB*o,const char*s,size_t n){const char*e=s+n;int d=0,skip=0;while(s<e){if(*s=='{'){d++;s++;if(s+1<e&&s[0]=='\\'&&s[1]=='*'&&!skip)skip=d;}else if(*s=='}'){if(skip==d)skip=0;d--;s++;}
	else if(*s=='\\'){s++;if(s>=e)break;if(*s=='\''&&s+2<e){char h[3]={s[1],s[2],0};if(!skip)ch(o,cp1252(strtoul(h,NULL,16)));s+=3;}else if(!isalpha((u8)*s)){if(!skip){if(*s=='~')o->sp=true;else if(*s=='\n'||*s=='\r')nl(o);else if(*s!='-'&&*s!='*')ch(o,*s);}s++;}
		else{const char*w=s;while(s<e&&isalpha((u8)*s))s++;size_t k=s-w;long v=0;bool hv=false;if(s<e&&(*s=='-'||isdigit((u8)*s))){char*q;v=strtol(s,&q,10);s=q;hv=true;}if(s<e&&*s==' ')s++;(void)hv;
			if(tagis(w,k,"fonttbl colortbl stylesheet info pict header footer")){if(!skip)skip=d;}else if(!skip){if(tagis(w,k,"par line sect page"))nl(o);else if(tagis(w,k,"tab"))o->sp=true;else if(tagis(w,k,"emdash"))ch(o,0x2014);else if(tagis(w,k,"endash"))ch(o,0x2013);else if(tagis(w,k,"rquote"))ch(o,0x2019);else if(tagis(w,k,"lquote"))ch(o,0x2018);else if(tagis(w,k,"ldblquote"))ch(o,0x201c);else if(tagis(w,k,"rdblquote"))ch(o,0x201d);else if(k==1&&*w=='u'){ch(o,v<0?v+65536:v);if(s<e&&*s=='?')s++;}}}}
	else if(*s=='\n'||*s=='\r')s++;else{if(!skip){if(*s==' ')o->sp=true;else ch(o,cp1252(*s));}s++;}}nl(o);}
static void attr(const char*s,const char*e,const char*a,char*out,size_t m){out[0]=0;size_t k=strlen(a);for(const char*p=s;p+k+2<e;p++)if(!strncmp(p,a,k)&&p[k]=='='&&(p[-1]==' '||p[-1]=='\n'||p[-1]=='\t'||p[-1]=='\r')){char q=p[k+1];const char*b=p+k+2,*c=memchr(b,q,e-b);if(c&&(size_t)(c-b)<m){memcpy(out,b,c-b);out[c-b]=0;}return;}}
static void unpct(char*s){char*o=s;while(*s){if(*s=='%'&&isxdigit((u8)s[1])&&isxdigit((u8)s[2])){char h[3]={s[1],s[2],0};*o++=strtoul(h,NULL,16);s+=3;}else *o++=*s++;}*o=0;}
static char*epub_opf(Zip*z,char*opf,size_t on,char*base,size_t bn){size_t n;opf[0]=0;char*c=(char*)zip_read(z,zip_find(z,"META-INF/container.xml"),&n,1<<20);if(c){char*r=strstr(c,"<rootfile ");if(r){char*g=strchr(r,'>');if(g)attr(r,g+1,"full-path",opf,on);}free(c);}
	char*d=(char*)zip_read(z,zip_find(z,opf),&n,4<<20);if(!d)return NULL;snprintf(base,bn,"%s",opf);char*sl=strrchr(base,'/');if(sl)sl[1]=0;else base[0]=0;return d;}
static bool epub(SB*o,Zip*z,bool probe){ // the spine gives the reading order
	char opf[256],base[256];char*d=epub_opf(z,opf,sizeof opf,base,sizeof base);if(!d)return false;int got=0;
	for(char*p=strstr(d,"<spine");p&&(p=strstr(p,"itemref"));p+=7){if(probe&&o->n>40)break;char*g=strchr(p,'>');if(!g)break;if(p[-1]=='/')continue;char id[128];attr(p,g+1,"idref",id,sizeof id);if(!id[0])continue;
		for(char*m=d;(m=strstr(m,"item"));m+=4){if(m==d||(m[-1]!='<'&&m[-1]!=':')||(m[4]!=' '&&m[4]!='\n'&&m[4]!='\t'&&m[4]!='\r'))continue;char*h=strchr(m,'>');if(!h)break;char i2[128],hr[256],full[520];attr(m,h+1,"id",i2,sizeof i2);if(strcmp(id,i2))continue;attr(m,h+1,"href",hr,sizeof hr);unpct(hr);snprintf(full,sizeof full,"%s%s",base,hr);size_t k;u8*x=zip_read(z,zip_find(z,full),&k,TMAX);if(x){size_t before=o->n;nl(o);if(o->n)raw(o,"\x02",1);size_t mark=o->n;char*t=to_utf8(x,&k);if(t)markup(o,t,k);free(t);if(o->n==mark)o->n=before;else got++;}break;}}
	free(d);return got>0;}
// the cover picture inside an epub, and its author
u8*epub_cover(const char*path,size_t*n,char*author,size_t an){
	Zip*z=zip_open(path);if(!z)return NULL;char opf[256],base[256],hr[256]="",id[128]="",a[256],b[256],c[256],full[520];char*d=epub_opf(z,opf,sizeof opf,base,sizeof base);u8*r=NULL;if(!d){zip_close(z);return NULL;}
	char*p=strstr(d,"<dc:creator");if(p&&(p=strchr(p,'>'))){char*e=strchr(p,'<');size_t k=e?e-p-1:0;if(k&&k<an){SB s={0};s.bol=true;markup(&s,p+1,k);while(s.n&&s.b[s.n-1]=='\n')s.n--;if(s.n&&s.n<an){memcpy(author,s.b,s.n);author[s.n]=0;}free(s.b);}}
	for(p=d;(p=strstr(p,"<meta"));p+=5){char*e=strchr(p,'>');if(!e)break;attr(p,e+1,"name",a,sizeof a);if(!strcmp(a,"cover")){attr(p,e+1,"content",id,sizeof id);break;}}
	for(int pass=0;pass<3&&!hr[0];pass++)for(p=d;(p=strstr(p,"<item"));p+=5){if(p[5]!=' '&&p[5]!='\n'&&p[5]!='\t'&&p[5]!='\r')continue;char*e=strchr(p,'>');if(!e)break;attr(p,e+1,"href",b,sizeof b);if(!ext_is(b,"jpg jpeg png webp"))continue;attr(p,e+1,"id",c,sizeof c);attr(p,e+1,"properties",a,sizeof a);if(pass==0?strstr(a,"cover-image")!=NULL:pass==1?id[0]&&!strcmp(id,c):strcasestr(b,"cover")||strcasestr(c,"cover")){snprintf(hr,sizeof hr,"%s",b);break;}}
	if(hr[0]){unpct(hr);snprintf(full,sizeof full,"%s%s",base,hr);r=zip_read(z,zip_find(z,full),n,8u<<20);}
	free(d);zip_close(z);return r;}
static char*load(const char*path,size_t*n,bool probe){
	SB o={0};o.bol=true;bool ok=false;size_t k;
	if(ext_is(path,"epub docx odt")){Zip*z=zip_open(path);if(z){if(ext_is(path,"epub"))ok=epub(&o,z,probe);else{u8*x=zip_read(z,zip_find(z,ext_is(path,"odt")?"content.xml":"word/document.xml"),&k,16u<<20);if(x){markup(&o,(char*)x,k);free(x);ok=true;}}zip_close(z);}}
	else{u8*d=slurp(path,&k,probe?1u<<20:TMAX);if(d){char*t=to_utf8(d,&k);if(t){if(k>5&&!strncmp(t,"{\\rtf",5))rtf(&o,t,k);else if(ext_is(path,"html htm fb2"))markup(&o,t,k);else plain(&o,t,k,ext_is(path,"md"));free(t);ok=true;}}}
	if(!ok||o.fail||!o.n){free(o.b);return NULL;}
	while(o.n&&(u8)o.b[o.n-1]<=' ')o.n--;o.b[o.n]=0;if(!o.n){free(o.b);return NULL;}*n=o.n;return o.b;}
char*doc_text(const char*path,size_t*n){return load(path,n,false);}
// can the reader show this file? Looks only as far as the first readable text.
bool doc_ok(const char*path){size_t n;char*t=load(path,&n,true);free(t);return t!=NULL;}

char*text_file(const char*path,size_t max,size_t*n){u8*d=slurp(path,n,max);return d?to_utf8(d,n):NULL;}
