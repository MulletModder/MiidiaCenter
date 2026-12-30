#ifndef __3DS__
// Software renderer for the PC test build. Same interface as gfx_3ds.c.
#include "gfx_common.h"
struct Tex { int w,h,fmt; void *d; };
u8 fb[3][400*240*4]; static float zb[3][400*240]; static int cur; static float P[16], M[12]; int host_verts;
static struct { Vtx *v; int n; } st[12]; static int nst;
void gfx_init(void){} void gfx_exit(void){} bool gfx_frame_begin(void){host_verts=0;return true;} void gfx_frame_end(void){}
static int SW(void){return cur==SCR_BOTTOM?320:400;}
void gfx_target(int s,u32 c){cur=s; for(int i=0;i<SW()*240;i++){memcpy(fb[s]+i*4,&c,4);zb[s][i]=1e9;}}
void gfx_persp(float f,float iod){float t=1/tanf(f*PI_F/360),n=.05f; memset(P,0,sizeof P); P[0]=t*240/400;P[5]=t;P[3]=iod*P[0]; P[2]=-iod*P[0]/-1.9f*0; P[2]=iod*P[0]/1.9f; P[14]=-1; (void)n;}
void gfx_ortho(void){memset(P,0,sizeof P);P[0]=2.f/SW();P[3]=-1;P[5]=-2.f/240;P[7]=1;P[15]=1;memset(M,0,sizeof M);M[0]=M[5]=M[10]=1;}
void gfx_mtx(const float m[12]){memcpy(M,m,sizeof M);}
typedef struct {float x,y,w,u,v,c[4];} SV;
static void samp(Tex*t,float u,float v,float o[4]){ float fx=u*t->w-.5f,fy=v*t->h-.5f;int x=floorf(fx),y=floorf(fy);fx-=x;fy-=y;o[0]=o[1]=o[2]=o[3]=0;
 for(int j=0;j<2;j++)for(int i=0;i<2;i++){int X=CLAMP(x+i,0,t->w-1),Y=CLAMP(y+j,0,t->h-1);float w=(i?fx:1-fx)*(j?fy:1-fy); if(t->fmt==TEX_A8){o[3]+=w*((u8*)t->d)[Y*t->w+X]/255.f;} else if(t->fmt==TEX_5551){u16 p=((u16*)t->d)[Y*t->w+X];o[0]+=w*(p>>11)/31.f;o[1]+=w*(p>>6&31)/31.f;o[2]+=w*(p>>1&31)/31.f;o[3]+=w*(p&1);} else if(t->fmt==TEX_4444){u16 p=((u16*)t->d)[Y*t->w+X];o[0]+=w*(p>>12)/15.f;o[1]+=w*(p>>8&15)/15.f;o[2]+=w*(p>>4&15)/15.f;o[3]+=w*(p&15)/15.f;} else {u16 p=((u16*)t->d)[Y*t->w+X];o[0]+=w*(p>>11)/31.f;o[1]+=w*(p>>5&63)/63.f;o[2]+=w*(p&31)/31.f;o[3]+=w;}}}
static void tri(Tex*t,int fl,SV*a,SV*b,SV*c){ int W=SW(); SV*q[3]={a,b,c}; float X[3],Y[3],I[3]; for(int i=0;i<3;i++){I[i]=1/q[i]->w;X[i]=(q[i]->x*I[i]+1)*.5f*W;Y[i]=(1-q[i]->y*I[i])*120;}
 float A=(X[1]-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(Y[1]-Y[0]); if(fabsf(A)<1e-6f)return;
 int x0=CLAMP(floorf(fminf(X[0],fminf(X[1],X[2]))),0,W),x1=CLAMP(ceilf(fmaxf(X[0],fmaxf(X[1],X[2]))),0,W),y0=CLAMP(floorf(fminf(Y[0],fminf(Y[1],Y[2]))),0,240),y1=CLAMP(ceilf(fmaxf(Y[0],fmaxf(Y[1],Y[2]))),0,240);
 bool tl[3]; for(int i=0;i<3;i++){int j=(i+1)%3,k=(i+2)%3; float dx=X[k]-X[j],dy=Y[k]-Y[j]; if(A<0){dx=-dx;dy=-dy;} tl[i]=dy<0||(dy==0&&dx>0);}
 for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){float px=x+.5f,py=y+.5f,w[3];bool in=true;for(int i=0;i<3&&in;i++){int j=(i+1)%3,k=(i+2)%3;w[i]=((X[j]-px)*(Y[k]-py)-(X[k]-px)*(Y[j]-py))/A;if(w[i]<0||(w[i]==0&&!tl[i]))in=false;}if(!in)continue;
  float iw=w[0]*I[0]+w[1]*I[1]+w[2]*I[2],z=1/iw;float*zp=&zb[cur][y*W+x]; if((fl&G_DEPTH)&&z>*zp*1.00001f)continue;
  float g[6];for(int k=0;k<6;k++){g[k]=0;for(int i=0;i<3;i++)g[k]+=w[i]*I[i]*(&q[i]->u)[k];g[k]*=z;}
  float o[4]={g[2],g[3],g[4],g[5]},s[4]; if(t){samp(t,g[0],g[1],s); if(t->fmt==TEX_A8)o[3]*=s[3]; else for(int k=0;k<4;k++)o[k]*=s[k];}
  u8*d=fb[cur]+(y*W+x)*4;for(int k=0;k<3;k++){float dk=d[k]/255.f;float r=fl&G_OPAQUE?o[k]:fl&G_ADD?dk+o[k]*o[3]:o[k]*o[3]+dk*(1-o[3]);d[k]=CLAMP(r,0,1)*255+.5f;}
  if((fl&G_DEPTH)&&!(fl&G_NOWRITE))*zp=z;}}
void gfx_draw(Tex*t,int fl,const Vtx*v,int n){host_verts+=n; for(int i=0;i+2<n;i+=3){SV s[3];for(int k=0;k<3;k++){const Vtx*p=v+i+k;float x=M[0]*p->x+M[1]*p->y+M[2]*p->z+M[3],y=M[4]*p->x+M[5]*p->y+M[6]*p->z+M[7],z=M[8]*p->x+M[9]*p->y+M[10]*p->z+M[11];s[k]=(SV){P[0]*x+P[2]*z+P[3],P[5]*y+P[7],P[14]*z+P[15],p->u,p->v,{(p->c&255)/255.f,(p->c>>8&255)/255.f,(p->c>>16&255)/255.f,(p->c>>24)/255.f}};}
  SV o[4];int m=0;for(int k=0;k<3;k++){SV*a=&s[k],*b=&s[(k+1)%3];float n0=.05f;if(a->w>=n0)o[m++]=*a;if((a->w>=n0)!=(b->w>=n0)){float f=(n0-a->w)/(b->w-a->w);for(int j=0;j<9;j++)(&o[m].x)[j]=(&a->x)[j]+f*((&b->x)[j]-(&a->x)[j]);m++;}}
  if(m>=3)tri(t,fl,&o[0],&o[1],&o[2]);if(m==4)tri(t,fl,&o[0],&o[2],&o[3]);}}
int gfx_static(const Vtx*v,int n){st[nst].v=malloc(n*sizeof*v);memcpy(st[nst].v,v,n*sizeof*v);st[nst].n=n;return nst++;}
void gfx_draw_static(int i,Tex*t,int fl){int h=host_verts;gfx_draw(t,fl,st[i].v,st[i].n);host_verts=h;}
void gfx_draw_mix(int i,Tex*a,Tex*b,float k,u32 tint,int fl){int h=host_verts;static Vtx*c;static int cn;if(cn<st[i].n){cn=st[i].n;c=realloc(c,cn*sizeof*c);}static Tex mx[12];Tex*m=&mx[i];static float mk[12]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
	if(b&&mk[i]!=k){mk[i]=k;int N=a->w*a->h;if(!m->d)m->d=malloc(N*2);m->w=a->w;m->h=a->h;m->fmt=a->fmt;u16*x=a->d,*y=b->d,*o=m->d;for(int j=0;j<N;j++){float r=(x[j]>>11)*(1-k)+(y[j]>>11)*k,g=(x[j]>>5&63)*(1-k)+(y[j]>>5&63)*k,l=(x[j]&31)*(1-k)+(y[j]&31)*k;o[j]=(int)(r+.5f)<<11|(int)(g+.5f)<<5|(int)(l+.5f);if(a->fmt==TEX_5551){r=(x[j]>>11)*(1-k)+(y[j]>>11)*k;g=(x[j]>>6&31)*(1-k)+(y[j]>>6&31)*k;l=(x[j]>>1&31)*(1-k)+(y[j]>>1&31)*k;o[j]=(int)(r+.5f)<<11|(int)(g+.5f)<<6|(int)(l+.5f)<<1|(x[j]&1);}}}
	for(int j=0;j<st[i].n;j++){c[j]=st[i].v[j];c[j].c=tint;}gfx_draw(b?m:a,fl,c,st[i].n);host_verts=h;}
float host_slider; float gfx_slider(void){return save.flat?0:host_slider;}void gfx_rate(int f){(void)f;}void gfx_load(float*c,float*g){*c=5.2f;*g=3.1f;}
long host_texmem;
Tex*tex_new(int w,int h,int fmt){if((w&(w-1))||(h&(h-1))||w<8||h<8||w>1024||h>1024){fprintf(stderr,"BAD TEXTURE SIZE %dx%d\n",w,h);abort();}Tex*t=calloc(1,sizeof*t);t->w=w;t->h=h;t->fmt=fmt;t->d=calloc(w*h,2);host_texmem+=w*h*(fmt!=TEX_A8?2:1);return t;}
void tex_free(Tex*t){if(t){host_texmem-=t->w*t->h*(t->fmt!=TEX_A8?2:1);free(t->d);free(t);}} int tex_w(Tex*t){return t->w;} int tex_h(Tex*t){return t->h;}
void tex_put(Tex*t,const void*px,int w,int h,int s){int b=t->fmt!=TEX_A8?2:1;if(w>t->w)w=t->w;if(h>t->h)h=t->h;for(int y=0;y<h;y++)memcpy((u8*)t->d+y*t->w*b,(const u8*)px+y*s*b,w*b);}
void tex_yuv(Tex*t,const u8*const p[3],const int s[3],int w,int h){w&=~7;h&=~7;for(int y=0;y<h;y++)for(int x=0;x<w;x++){int c=298*(p[0][y*s[0]+x]-16)+128,u=p[1][(y>>1)*s[1]+(x>>1)]-128,v=p[2][(y>>1)*s[2]+(x>>1)]-128;int r=(c+409*v)>>8,g=(c-100*u-208*v)>>8,b=(c+516*u)>>8;r=CLAMP(r,0,255);g=CLAMP(g,0,255);b=CLAMP(b,0,255);((u16*)t->d)[y*t->w+x]=(r>>3)<<11|(g>>2)<<5|b>>3;}}
#endif
