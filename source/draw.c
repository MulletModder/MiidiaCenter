// Text, icons and shapes on top of gfx.h
#include "app.h"
#include <zlib.h>
#include <stdarg.h>
typedef struct { u16 cp,x,y; u8 w,h; signed char ox,oy; u16 adv; } __attribute__((packed)) Glyph;
struct Font { int w,h,n,asc,desc; Glyph *g; Tex *t; u16 fast[0x500]; };
Font *F12,*F16,*F28,*FR[3],*FRH; Tex *T_icons;
static float cy0,cy1;
void clip_y(float a,float b){cy0=a;cy1=b;}
u32 mixc(u32 a,u32 b,float t){u32 r=0;for(int i=0;i<4;i++){float x=a>>(i*8)&255,y=b>>(i*8)&255;r|=(u32)(x+(y-x)*t)<<(i*8);}return r;}
void *load_z(const char *path,size_t *n){ FILE*f=fopen(plat_path(path),"rb"); if(!f)return NULL; u32 raw; fseek(f,0,SEEK_END); long sz=ftell(f)-4; rewind(f); if(fread(&raw,4,1,f)!=1||sz<=0){fclose(f);return NULL;}
	u8*c=malloc(sz),*o=malloc(raw+1); uLongf dl=raw; bool ok=c&&o&&fread(c,1,sz,f)==(size_t)sz&&uncompress(o,&dl,c,sz)==Z_OK; fclose(f); free(c); if(!ok){free(o);return NULL;} if(n)*n=dl; return o; }
static Font *font_load(const char *p){ size_t n; u8*d=load_z(p,&n); if(!d)return NULL; Font*f=calloc(1,sizeof*f); u16 h[3]; memcpy(h,d+4,6); s16 a[2]; memcpy(a,d+10,4); f->w=h[0];f->h=h[1];f->n=h[2];f->asc=a[0];f->desc=a[1];
	f->g=malloc(f->n*sizeof(Glyph)); memcpy(f->g,d+16,f->n*sizeof(Glyph)); f->t=tex_new(f->w,f->h,TEX_A8); tex_put(f->t,d+16+f->n*sizeof(Glyph),f->w,f->h,f->w); free(d); for(int i=0;i<f->n;i++) if(f->g[i].cp<0x500) f->fast[f->g[i].cp]=i+1; return f; }
static Glyph *glyph(Font*f,u32 cp){ if(cp<0x500){ if(f->fast[cp]) return &f->g[f->fast[cp]-1]; } else { int a=0,b=f->n-1; while(a<=b){int m=(a+b)/2; if(f->g[m].cp==cp)return &f->g[m]; if(f->g[m].cp<cp)a=m+1; else b=m-1;} }
	if(cp==0xa0||(cp>=0x2000&&cp<=0x200a))return &f->g[f->fast[' ']-1]; if(cp==0x200b||cp==0xfeff||cp==0xad||(cp>=0x300&&cp<0x370)||cp<32)return NULL; return f->fast['?']?&f->g[f->fast['?']-1]:NULL; }
u32 utf8(const char **s){ const u8*p=(const u8*)*s; u32 c=*p++; int n=c<0x80?0:c<0xc0?0:c<0xe0?1:c<0xf0?2:3; if(n){c&=0x3f>>n; while(n--&&(*p&0xc0)==0x80)c=c<<6|(*p++&0x3f);} *s=(const char*)p; return c; }
int glyph_adv(Font*f,u32 cp){Glyph*g=glyph(f,cp);return g?g->adv:0;} int text_h(Font*f){return f->asc+f->desc;}
void draw_init(void){ F12=font_load("romfs:/gfx/ui12.fnt");F16=font_load("romfs:/gfx/ui16.fnt");F28=font_load("romfs:/gfx/ui28.fnt");FR[0]=font_load("romfs:/gfx/rd13.fnt");FR[1]=font_load("romfs:/gfx/rd16.fnt");FR[2]=font_load("romfs:/gfx/rd20.fnt");FRH=font_load("romfs:/gfx/rdh.fnt"); u8*d=load_z("romfs:/gfx/icons.a8",NULL); T_icons=tex_new(256,128,TEX_A8); if(d)tex_put(T_icons,d,256,128,256); free(d); }
// ---- batching: quads that share a texture go out in one draw
static Vtx bv[6*512]; static int bn; static Tex *bt; static int bf;
static void flush(void){ if(bn)gfx_draw(bt,bf,bv,bn); bn=0; }
static void push(Tex*t,int fl,const Vtx q[4]){ if(bn&&(bt!=t||bf!=fl||bn+6>6*512))flush(); bt=t;bf=fl; bv[bn++]=q[0];bv[bn++]=q[1];bv[bn++]=q[2];bv[bn++]=q[0];bv[bn++]=q[2];bv[bn++]=q[3]; }
void batch_begin(void){flush();} void batch_end(void){flush();}
static void q2(Tex*t,float x,float y,float w,float h,float u0,float v0,float u1,float v1,u32 c){
	if(cy1>cy0){ if(y>=cy1||y+h<=cy0)return; if(y<cy0){float k=(cy0-y)/h;v0+=(v1-v0)*k;h-=cy0-y;y=cy0;} if(y+h>cy1){float k=(cy1-y)/h;v1=v0+(v1-v0)*k;h=cy1-y;} }
	push(t,0,(Vtx[4]){{x,y,0,u0,v0,c},{x,y+h,0,u0,v1,c},{x+w,y+h,0,u1,v1,c},{x+w,y,0,u1,v0,c}}); }
void rect(float x,float y,float w,float h,u32 c){q2(NULL,x,y,w,h,0,0,0,0,c);}
void image(Tex*t,float x,float y,float w,float h,float u0,float v0,float u1,float v1,u32 c){q2(t,x,y,w,h,u0,v0,u1,v1,c);}
void icon(int id,float x,float y,float s,u32 c){float u=id%10*25,v=id/10*25;q2(T_icons,x,y,s,s,u/256,v/128,(u+25)/256,(v+25)/128,c);}
void circle(float x,float y,float r,u32 c){float u=(IC_DOT%10)*25+12.5f,v=(IC_DOT/10)*25+12.5f,k=r/11*12;(void)k;q2(T_icons,x-r,y-r,2*r,2*r,(u-11)/256,(v-11)/128,(u+11)/256,(v+11)/128,c);}
void rrect(float x,float y,float w,float h,float r,u32 c){ if(cy1>cy0&&(y>=cy1||y+h<=cy0))return; if(2*r>h)r=h/2; if(2*r>w)r=w/2; float u=(IC_DOT%10)*25+12.5f,v=(IC_DOT/10)*25+12.5f,k=11;
	float U[4]={(u-k)/256,u/256,u/256,(u+k)/256},V[4]={(v-k)/128,v/128,v/128,(v+k)/128},X[4]={x,x+r,x+w-r,x+w},Y[4]={y,y+r,y+h-r,y+h};
	for(int j=0;j<3;j++)for(int i=0;i<3;i++)if(X[i+1]>X[i]&&Y[j+1]>Y[j])q2(T_icons,X[i],Y[j],X[i+1]-X[i],Y[j+1]-Y[j],U[i],V[j],U[i+1],V[j+1],c); }
void line2(float x0,float y0,float x1,float y1,float w,u32 c){float dx=x1-x0,dy=y1-y0,l=sqrtf(dx*dx+dy*dy);if(l<.01f)return;dx*=w/2/l;dy*=w/2/l;push(NULL,0,(Vtx[4]){{x0-dy,y0+dx,0,0,0,c},{x1-dy,y1+dx,0,0,0,c},{x1+dy,y1-dx,0,0,0,c},{x0+dy,y0-dx,0,0,0,c}});}
float text_w(Font*f,const char*s){int w=0;while(*s){Glyph*g=glyph(f,utf8(&s));if(g)w+=g->adv;}return w/16.f;}
static float textn(Font*f,float x,float y,u32 c,const char*s,const char*e){float px=x;y=floorf(y+f->asc);while(*s&&(!e||s<e)){Glyph*g=glyph(f,utf8(&s));if(!g)continue;if(g->w)q2(f->t,floorf(px+.5f)+g->ox,y+g->oy,g->w,g->h,(float)g->x/f->w,(float)g->y/f->h,(float)(g->x+g->w)/f->w,(float)(g->y+g->h)/f->h,c);px+=g->adv/16.f;}return px-x;}
float text(Font*f,float x,float y,u32 c,const char*s){return textn(f,x,y,c,s,NULL);}
float textf(Font*f,float x,float y,u32 c,const char*fmt,...){char b[256];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);return text(f,x,y,c,b);}
void text_c(Font*f,float cx,float y,u32 c,const char*s){text(f,floorf(cx-text_w(f,s)/2),y,c,s);}
void text_fit(Font*f,float x,float y,float w,u32 c,const char*s){ if(text_w(f,s)<=w){text(f,x,y,c,s);return;} float dot=text_w(f,"..."),a=0;const char*p=s;while(*p){const char*q=p;Glyph*g=glyph(f,utf8(&q));float k=g?g->adv/16.f:0;if(a+k+dot>w)break;a+=k;p=q;}textn(f,x,y,c,s,p);text(f,x+a,y,c,"...");}
void quad3(Tex*t,int fl,const float a[3],const float b[3],const float c[3],const float d[3],float u0,float v0,float u1,float v1,u32 k){push(t,fl,(Vtx[4]){{a[0],a[1],a[2],u0,v0,k},{b[0],b[1],b[2],u1,v0,k},{c[0],c[1],c[2],u1,v1,k},{d[0],d[1],d[2],u0,v1,k}});}
void text3(Font*f,const float o[3],const float r[3],const float d[3],float z,u32 c,const char*s,int fl){ (void)z; float px=0; while(*s){Glyph*g=glyph(f,utf8(&s));if(!g)continue; if(g->w){float x0=px+g->ox,y0=f->asc+g->oy,x1=x0+g->w,y1=y0+g->h,p[4][3];float X[4]={x0,x1,x1,x0},Y[4]={y0,y0,y1,y1};for(int i=0;i<4;i++)for(int k=0;k<3;k++)p[i][k]=o[k]+r[k]*X[i]+d[k]*Y[i];quad3(f->t,fl,p[0],p[1],p[2],p[3],(float)g->x/f->w,(float)g->y/f->h,(float)(g->x+g->w)/f->w,(float)(g->y+g->h)/f->h,c);}px+=g->adv/16.f;} }
// break text into lines that fit; returns how many
int text_wrap(Font*f,const char*s,float w,char out[][128],int max){int n=0;while(*s&&n<max){while(*s==' '||*s=='\n')s++;if(!*s)break;const char*p=s,*brk=NULL;int x=0;while(*p&&*p!='\n'){const char*r=p;u32 c=utf8(&r);int a=glyph_adv(f,c);if(c==' ')brk=p;else if(x+a>w*16&&p>s)break;x+=a;p=r;}
	const char*e=p,*nx=p;if(*p&&*p!='\n'&&brk&&brk>s){e=brk;nx=brk+1;}int k=(int)(e-s)<127?(int)(e-s):127;memcpy(out[n],s,k);out[n][k]=0;n++;s=nx;}return n;}
