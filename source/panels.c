// Finds the panels on a comic page. The gutters are the page colour that can be reached from the edge of the
// page; what they enclose are panels. Pages without gutters are split into screen-sized parts instead.
#include "app.h"
#define G 256
static u8 m[G*G];static short st_[G*G*2];static int W,H; // m: 1 page colour, 2 gutter, 4 counted
typedef struct{int x0,y0,x1,y1,a;}Box;static Box bx[128];static int nb;
static float gut(int x0,int y0,int x1,int y1,int f){int n=0;for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)n+=(m[y*W+x]&f)!=0;return n/(float)((x1-x0)*(y1-y0));}
static void put(int x0,int y0,int x1,int y1){if(nb<128)bx[nb++]=(Box){x0,y0,x1,y1,(x1-x0)*(y1-y0)};}
// cut a box along rows or columns that are nearly all gutter (a speech balloon may cross it)
static void cut(int x0,int y0,int x1,int y1,int f,float thr,int depth){
	while(x1-x0>4&&gut(x0,y0,x0+1,y1,f)>=thr)x0++;while(x1-x0>4&&gut(x1-1,y0,x1,y1,f)>=thr)x1--;while(y1-y0>4&&gut(x0,y0,x1,y0+1,f)>=thr)y0++;while(y1-y0>4&&gut(x0,y1-1,x1,y1,f)>=thr)y1--;
	if(depth<6){int mh=H/14,mw=W/7;for(int y=y0+mh;y<y1-mh;y++)if(gut(x0,y,x1,y+1,f)>=thr){cut(x0,y0,x1,y,f,thr,depth+1);cut(x0,y,x1,y1,f,thr,depth+1);return;}for(int x=x0+mw;x<x1-mw;x++)if(gut(x,y0,x+1,y1,f)>=thr){cut(x0,y0,x,y1,f,thr,depth+1);cut(x,y0,x1,y1,f,thr,depth+1);return;}}
	put(x0,y0,x1,y1);}
static bool good(void){ // drop crumbs, join boxes that sit in each other, and see whether the rest covers the page
	int o=0;for(int i=0;i<nb;i++){Box b=bx[i];if(b.x1-b.x0>=W*.11f&&b.y1-b.y0>=H*.05f&&b.a>=W*H*.012f)bx[o++]=b;}nb=o;
	for(bool again=true;again;){again=false;for(int i=0;i<nb&&!again;i++)for(int k=i+1;k<nb;k++){Box*a=&bx[i],*b=&bx[k];int w=(a->x1<b->x1?a->x1:b->x1)-(a->x0>b->x0?a->x0:b->x0),h=(a->y1<b->y1?a->y1:b->y1)-(a->y0>b->y0?a->y0:b->y0);if(w>0&&h>0&&w*h>.6f*(a->a<b->a?a->a:b->a)){a->x0=a->x0<b->x0?a->x0:b->x0;a->y0=a->y0<b->y0?a->y0:b->y0;a->x1=a->x1>b->x1?a->x1:b->x1;a->y1=a->y1>b->y1?a->y1:b->y1;a->a=(a->x1-a->x0)*(a->y1-a->y0);*b=bx[--nb];again=true;break;}}}
	int s=0;for(int i=0;i<nb;i++)s+=bx[i].a;return nb>=2&&nb<=24&&s>.42f*W*H;}
static bool before(Box*a,Box*b){int h=(a->y1<b->y1?a->y1:b->y1)-(a->y0>b->y0?a->y0:b->y0),q=a->y1-a->y0<b->y1-b->y0?a->y1-a->y0:b->y1-b->y0;return h>q*.35f?a->x0<b->x0:a->y0<b->y0;}
static int emit(Panel*o,int n,float x,float y,float w,float h,float px,bool whole){ // px: page width / height
	float as=w*px/h,vh=w*px/1.30f; // a tall, narrow panel is read top to bottom in steps, a very wide one left to right
	if(!whole)vh=.37f*px;
	if(whole?as<.95f:(w<.6f&&.65f*px/h<1.3f)){int k=(int)ceilf((h-vh*.12f)/(vh*.88f));if(k<2)k=2;for(int i=0;i<k&&n<MAXP;i++)o[n++]=(Panel){x,y+(h-vh)*i/(k-1),w,vh};}
	else if(as>2.3f&&w>.7f){float vw=w*.56f;for(int i=0;i<2&&n<MAXP;i++)o[n++]=(Panel){x+(w-vw)*i,y,vw,h};}
	else if(n<MAXP)o[n++]=(Panel){x,y,w,h};return n;}
int find_panels(const u16*px,int w,int h,int stride,Panel*out){
	int k=(( w>h?w:h)+G-1)/G;if(k<1)k=1;W=w/k;H=h/k;if(W<8||H<8){out[0]=(Panel){0,0,1,1};return 1;}
	static u8 c[G*G][3];for(int y=0;y<H;y++)for(int x=0;x<W;x++){int r=0,g=0,b=0,n=0;for(int j=0;j<k;j+=k>1?k/2:1)for(int i=0;i<k;i+=k>1?k/2:1){int p=px[(y*k+j)*stride+x*k+i];r+=p>>11;g+=p>>6&31;b+=p&31;n++;}u8*q=c[y*W+x];q[0]=r*8/n;q[1]=g*8/n;q[2]=b*8/n;}
	bool ok=false;
	for(int go=0;go<3&&!ok;go++){int R=248,Q=248,B=248;if(go==2)R=Q=B=0;
		if(!go){static int hi[4096];memset(hi,0,sizeof hi);int e=2,bi=0;for(int y=0;y<H;y++)for(int x=0;x<W;x++)if(x<e||y<e||x>=W-e||y>=H-e){u8*q=c[y*W+x];int i=(q[0]>>4)<<8|(q[1]>>4)<<4|q[2]>>4;if(++hi[i]>hi[bi])bi=i;}long s[4]={0};for(int y=0;y<H;y++)for(int x=0;x<W;x++)if(x<e||y<e||x>=W-e||y>=H-e){u8*q=c[y*W+x];if(((q[0]>>4)<<8|(q[1]>>4)<<4|q[2]>>4)==bi){s[0]+=q[0];s[1]+=q[1];s[2]+=q[2];s[3]++;}}R=s[0]/s[3];Q=s[1]/s[3];B=s[2]/s[3];}
		for(int i=0;i<W*H;i++)m[i]=abs(c[i][0]-R)+abs(c[i][1]-Q)+abs(c[i][2]-B)<44;
		nb=0;if(go){cut(0,0,W,H,1,.985f,0);ok=good();continue;}
		int sp=0;
		#define PUSH(X,Y) {int i_=(Y)*W+(X);if(m[i_]==1){m[i_]=3;st_[sp*2]=X;st_[sp*2+1]=Y;sp++;}}
		for(int x=0;x<W;x++){PUSH(x,0)PUSH(x,H-1)}for(int y=0;y<H;y++){PUSH(0,y)PUSH(W-1,y)}
		while(sp){sp--;int x=st_[sp*2],y=st_[sp*2+1];if(x)PUSH(x-1,y)if(x<W-1)PUSH(x+1,y)if(y)PUSH(x,y-1)if(y<H-1)PUSH(x,y+1)}
		static Box cb[256];int nc=0;for(int i=0;i<W*H;i++)if(!(m[i]&6)){Box b={G,G,0,0,0};m[i]|=4;st_[0]=i%W;st_[1]=i/W;sp=1;while(sp){sp--;int x=st_[sp*2],y=st_[sp*2+1];b.a++;if(x<b.x0)b.x0=x;if(y<b.y0)b.y0=y;if(x>=b.x1)b.x1=x+1;if(y>=b.y1)b.y1=y+1;
				#define P2(X,Y) {int i_=(Y)*W+(X);if(!(m[i_]&6)){m[i_]|=4;st_[sp*2]=X;st_[sp*2+1]=Y;sp++;}}
				if(x)P2(x-1,y)if(x<W-1)P2(x+1,y)if(y)P2(x,y-1)if(y<H-1)P2(x,y+1)}
			if(b.a>W*H*.008f&&nc<256)cb[nc++]=b;}
		for(int i=0;i<nc;i++)cut(cb[i].x0,cb[i].y0,cb[i].x1,cb[i].y1,2,.86f,0);ok=good();}
	float a=(float)w/h;if(!ok)return emit(out,0,0,0,1,1,a,true);
	int n=0;while(nb&&n<MAXP){int p=0;for(int i=0;i<nb;i++){bool first=true;for(int j=0;j<nb;j++)if(j!=i&&before(&bx[j],&bx[i]))first=false;if(first){p=i;break;}if(bx[i].y0<bx[p].y0)p=i;}
		Box b=bx[p];bx[p]=bx[--nb];float x0=fmaxf(0,(b.x0-1.f)/W),y0=fmaxf(0,(b.y0-1.f)/H),x1=fminf(1,(b.x1+1.f)/W),y1=fminf(1,(b.y1+1.f)/H);n=emit(out,n,x0,y0,x1-x0,y1-y0,a,false);}
	return n;}
