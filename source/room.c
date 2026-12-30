// The revolving room on the top screen
#include "app.h"
static Tex*logo;static bool logo_try; // the lettering, 390x256 of 512x256
static void logo_load(void){if(logo_try)return;logo_try=true;size_t n;u16*d=load_z("romfs:/gfx/logo.tex",&n);if(d&&(logo=tex_new(512,256,TEX_4444)))tex_put(logo,d,512,256,512);free(d);}
struct View vw;int shelf_page,comic_page,sel[K_N];
#define R 2.2f
static Tex*rt[5],*rd_[5];static int rs[4];static u32 amb=0xffffffff;static float eye[3],fw_[3];static float covershow;
static u32 mulc(u32 a,u32 b){u32 o=0;for(int i=0;i<4;i++)o|=((a>>(i*8)&255)*(b>>(i*8)&255)/255)<<(i*8);return o;}
static void st(int k,float u,float v,float d,float o[3]){static const float S[4]={0,1,0,-1},C[4]={1,0,-1,0};float s=S[k],c=C[k];o[0]=s*(R-d)+c*u;o[1]=v;o[2]=-c*(R-d)+s*u;}
static void sq(Tex*t,int fl,int k,float u0,float v0,float u1,float v1,float d0,float d1,float tu,float tv,u32 c){float a[3],b[3],e[3],f[3];st(k,u0,v1,d1,a);st(k,u1,v1,d1,b);st(k,u1,v0,d0,e);st(k,u0,v0,d0,f);quad3(t,fl,a,b,e,f,0,0,tu,tv,c);}
static void splash(int i){if(!gfx_frame_begin())return;gfx_target(SCR_LEFT,HEX(0x0a1226));gfx_ortho();if(logo){image(logo,143,68,114,75,0,0,389.5f/512,255.5f/256,0xffffffff);}else text_c(F28,200,92,HEX(0xffd07a),APP_NAME);text_c(F12,200,160,HEX(0xb9c7bb),"Turning on the lamps");rrect(140,182,120,6,3,HEX(0x1c2946));rrect(140,182,12+36*i,6,3,HEX(0xe0a42e));batch_end();gfx_frame_end();}
// The room comes as a model (four sheets of texture) or as pictures of it: six faces of a cube around the middle, made by tools/bake.c.
// Only one of the two is in memory. An older 3DS gets the pictures at half size, and then has room for the daylight set.
static int ps_[6];static int inmem=-1;
static Tex*sheet_load(const char*name,int fmt,int w,int h,bool half){char p[64];snprintf(p,sizeof p,"romfs:/gfx/%s.tex",name);size_t n;u16*d=load_z(p,&n);if(!d||n<(size_t)w*h*2){free(d);return NULL;}
	if(half){for(int y=0;y<h/2;y++)for(int x=0;x<w/2;x++){const u16*s=d+y*2*w+x*2;u32 a[4]={s[0],s[1],s[w],s[w+1]};int r=0,g=0,b=0,q=0;for(int i=0;i<4;i++){r+=a[i]>>11;if(fmt==TEX_5551){g+=a[i]>>6&31;b+=a[i]>>1&31;q+=a[i]&1;}else{g+=a[i]>>5&63;b+=a[i]&31;}}d[y*(w/2)+x]=fmt==TEX_5551?(r+2)/4<<11|(g+2)/4<<6|(b+2)/4<<1|(q>=2):(r+2)/4<<11|(g+2)/4<<5|(b+2)/4;}w/=2;h/=2;}
	Tex*t=tex_new(w,h,fmt);if(t)tex_put(t,d,w,h,w);free(d);return t;}
static void room_free(void){for(int i=0;i<5;i++){tex_free(rt[i]);tex_free(rd_[i]);rt[i]=rd_[i]=NULL;}}
static bool room_load(int pre,bool boot){static const char*g[2][5]={{"shell","walls","a","b",NULL},{"pre0","pre1","pre2","pre3","pre4"}};char p[32];bool ok=true;for(int i=0;i<4+pre;i++){if(boot){snprintf(p,sizeof p,"room %d of %d",i+1,4+pre);boot_step(p);}splash(i<4?i:3);if(!boot&&!i)splash(0); // two frames on, the graphics chip has let go of the old sheets
		if(!i)room_free();int f=pre&&!i?TEX_5551:TEX_565,s=i<4?1024:512;bool half=pre&&!plat_is_new;if(!(rt[i]=sheet_load(g[pre][i],f,s,1024,half)))ok=false;
		if(plat_is_new||pre){snprintf(p,sizeof p,"%s_d",g[pre][i]);rd_[i]=sheet_load(p,f,s,1024,half);}} // an older 3DS has no space for the model's daylight set: it only gets the tint
	inmem=pre;return ok;}
void room_init(void){size_t n;logo_load();boot_step("first picture");splash(0);splash(0);if(!room_load(save.room,true)&&!save.room){save.room=1;room_load(1,true);}
	u8*d=load_z("romfs:/gfx/room.bin",&n);u32 o=4;if(d)for(int i=0;i<4;i++){u32 c;memcpy(&c,d+o,4);o+=4;Vtx*v=malloc(c*sizeof(Vtx));for(u32 j=0;j<c;j++){memcpy(&v[j],d+o,20);o+=20;v[j].c=0xffffffff;}rs[i]=gfx_static(v,c);free(v);}free(d);
	for(int k=0;k<5;k++){Vtx v[12];int m=0;const float H=2.05f,e=k<4?.5f/1024:1.f/512;for(int f=k;f<(k<4?k+1:6);f++){static const float S[4]={0,1,0,-1},C[4]={1,0,-1,0};float X[3]={1,0,0},U[3]={0,1,0},F[3]={0,0,0};if(f<4){X[0]=C[f];X[2]=S[f];F[0]=S[f];F[2]=-C[f];}else{F[1]=f==4?1:-1;U[1]=0;U[2]=f==4?1:-1;}
			static const int I[6]={0,1,2,0,2,3};for(int j=0;j<6;j++){int c=I[j];float x=c==1||c==2?1:-1,y=c<2?1:-1,tv=(1-y)/2;if(k==4)tv=(f-4)*.5f+e+tv*(.5f-2*e);Vtx*w=&v[m++];w->x=(F[0]+X[0]*x+U[0]*y)*H;w->y=1.32f+(F[1]+X[1]*x+U[1]*y)*H;w->z=(F[2]+X[2]*x+U[2]*y)*H;w->u=(x+1)/2;w->v=tv;w->c=0xffffffff;}}ps_[k]=gfx_static(v,m);}}
// changes over when the setting changed: the frame that was begun is closed first, as the loading picture needs its own
void room_mode(void){if(save.room==inmem||wifi_on)return;gfx_frame_end();if(!room_load(save.room,false)&&!save.room){save.room=1;room_load(1,false);ui_toast("Not enough memory for the full 3D room.");}while(!gfx_frame_begin())if(plat_dead)return;}
// ---- the sun. Its height comes from the console's clock and date, for a place at 40 degrees north.
static struct{float el,arc,day,night,moon;bool on;}sun;static u32 sky[4];
static float ss(float a,float b,float x){x=CLAMP((x-a)/(b-a),0,1);return x*x*(3-2*x);}
void sun_tick(void){
	static float next=-1;static int was=-1;if(app_t<next&&was==save.sun)return;next=app_t+1;was=save.sun;sun.on=save.sun;if(!sun.on){sun.day=sun.night=0;amb=0xffffffff;return;}
	int yd;float h;plat_clock(&yd,&h);float noon=yd>=67&&yd<305?13:12,dec=-.4091f*cosf(2*PI_F*(yd+10)/365.f),lat=40*PI_F/180,H=(h-noon)*PI_F/12;if(H>PI_F)H-=2*PI_F;if(H<-PI_F)H+=2*PI_F;   // clocks are an hour ahead in summer
	sun.el=asinf(CLAMP(sinf(lat)*sinf(dec)+cosf(lat)*cosf(dec)*cosf(H),-1,1))*180/PI_F;float Hs=acosf(CLAMP(-tanf(lat)*tanf(dec),-1,1));sun.arc=H/Hs;float M=H>0?H-PI_F:H+PI_F;sun.moon=M/(PI_F-Hs);
	sun.day=ss(-3,14,sun.el);sun.night=1-ss(-13,-2,sun.el);
	static const u32 K[3][4]={{0xf2915a,0xc9617a,0x5b478f,0x1d2a5e},{0xd3ecf5,0x9fd3ee,0x67b1e3,0x3f8cd0},{0x24305c,0x18204a,0x10163a,0x0a0e28}};
	for(int i=0;i<4;i++)sky[i]=mixc(mixc(HEX(K[0][i]),HEX(K[1][i]),ss(2,18,sun.el)),HEX(K[2][i]),sun.night);
	u32 day=plat_is_new?0xffffffff:HEX(0xfffdf8);amb=mixc(mixc(0xffffffff,day,sun.day),HEX(0xb4b0cc),sun.night);}
static void vq(const float p[4][3],const u32 c[4],int fl){batch_end();Vtx q[6];static const int I[6]={0,1,2,0,2,3};for(int i=0;i<6;i++){const float*a=p[I[i]];q[i]=(Vtx){a[0],a[1],a[2],0,0,c[I[i]]};}gfx_draw(NULL,fl,q,6);}
static void ball2(float u,float v,float d,float r,u32 in,u32 out,int fl){batch_end();Vtx q[60];int m=0;float c[3];st(0,u,v,d,c);for(int i=0;i<20;i++){float a=2*PI_F*i/20,b=2*PI_F*(i+1)/20,p[3],e[3];st(0,u+cosf(a)*r,v+sinf(a)*r,d,p);st(0,u+cosf(b)*r,v+sinf(b)*r,d,e);q[m++]=(Vtx){c[0],c[1],c[2],0,0,in};q[m++]=(Vtx){p[0],p[1],p[2],0,0,out};q[m++]=(Vtx){e[0],e[1],e[2],0,0,out};}gfx_draw(NULL,fl,q,m);}
static void draw_sky(void){bool fx=!save.plain;
	static const float B[5]={.95f,1.31f,1.67f,2.02f,2.15f};
	for(int s=-1;s<=1;s+=2){float a=s<0?-2.04f:1.40f,b=a+.64f;
		for(int i=0;i<4;i++){float p[4][3];st(0,a,B[i+1],-.068f,p[0]);st(0,b,B[i+1],-.068f,p[1]);st(0,b,B[i],-.068f,p[2]);st(0,a,B[i],-.068f,p[3]);u32 lo=sky[i],hi=sky[i<3?i+1:3];vq(p,(u32[4]){hi,hi,lo,lo},G_DEPTH);}
		float n=sun.night;if(n>.02f&&fx)for(int i=0;i<16;i++){float u=a+.03f+fmodf(i*.377f+s*.11f+1,1)*.58f,v=1.45f+fmodf(i*.618f+.3f,1)*.67f,q=.0035f+.002f*(i%3),t=.65f+.35f*sinf(app_t*(.8f+.13f*(i%5))+i);sq(NULL,G_DEPTH|G_NOWRITE,0,u-q,v-q,u+q,v+q,-.0672f,-.0672f,0,0,alpha(HEX(0xfff3d0),n*t));}
		batch_end();}
	if(sun.el>-6){float u=2.0f*sun.arc,v=1.13f+sun.el*.026f;u32 g=mixc(HEX(0xffb060),HEX(0xfff6d8),ss(2,16,sun.el));if(fx)ball2(u,v,-.0668f,.42f,alpha(g,.42f),g&0xffffff,G_DEPTH|G_NOWRITE|G_ADD);ball2(u,v,-.0664f,.062f,mixc(HEX(0xffd27a),HEX(0xfffbea),ss(0,14,sun.el)),mixc(HEX(0xffa04e),HEX(0xfff0b8),ss(0,14,sun.el)),G_DEPTH|G_NOWRITE);}
	if(sun.night>.05f){float m=fabsf(sun.moon),u=1.95f*sun.moon,v=1.15f+(1-m)*1.6f;if(fx)ball2(u,v,-.0668f,.2f,alpha(HEX(0xbfd0ff),.25f*sun.night),HEX(0xbfd0ff)&0xffffff,G_DEPTH|G_NOWRITE|G_ADD);ball2(u,v,-.0664f,.05f,alpha(HEX(0xf4f1e2),sun.night),alpha(HEX(0xd9dbe0),sun.night),G_DEPTH|G_NOWRITE);}
	if(sun.day>.05f&&fx)for(int i=0;i<6;i++){float w=.17f+.05f*(i%3),u=(i&1?1.4f:-2.04f)-w+fmodf(app_t*.006f+i*.41f,1)*(.64f+2*w),v=1.55f+.11f*i-(i&1)*.05f;u32 c=alpha(0xffffffff,.5f*sun.day);for(int j=0;j<3;j++)ball2(u+(j-1)*w*.45f,v+(j==1)*.02f,-.066f+.0002f*j,w*(j==1?.42f:.32f),c,0x00ffffff,G_DEPTH|G_NOWRITE);}
	u32 hc=mixc(mixc(HEX(0x231a35),HEX(0x4f7d5a),sun.day),HEX(0x0c1020),sun.night);
	for(int s=-1;s<=1;s+=2){float a=s<0?-2.04f:1.40f;for(int i=0;i<10;i++){float u0=a+.064f*i,u1=u0+.064f;
		#define HILL(u) (1.17f+.06f*sinf((u)*13+s)+.028f*sinf((u)*31))
		float p[4][3];st(0,u0,HILL(u0),-.064f,p[0]);st(0,u1,HILL(u1),-.064f,p[1]);st(0,u1,.95f,-.064f,p[2]);st(0,u0,.95f,-.064f,p[3]);u32 lo=mulc(hc,HEX(0xc8c8c8));vq(p,(u32[4]){hc,hc,lo,lo},G_DEPTH);}}
}
// sunlight through the panes onto the floor
static void draw_beams(void){if(!save.plain&&sun.el>4&&sun.el<72){float t=tanf(sun.el*PI_F/180),az=CLAMP(sun.arc*1.25f,-1.25f,1.25f),C=cosf(az)/t,S=-sinf(az)/t,f=.26f*ss(4,14,sun.el);u32 c=alpha(mixc(HEX(0xffb46a),HEX(0xfff0d0),ss(4,30,sun.el)),f);
		for(int s=-1;s<=1;s+=2)for(int j=0;j<2;j++)for(int i=0;i<2;i++){float a=(s<0?-2.03f:1.41f)+i*.325f,b=a+.295f,v0=j?1.64f:.96f,v1=j?2.14f:1.59f,mx=4.1f/C;if(v0>=mx)continue;if(v1>mx)v1=mx;
			float P[4][2]={{a+S*v1,C*v1},{b+S*v1,C*v1},{b+S*v0,C*v0},{a+S*v0,C*v0}},p[4][3];bool in=true;for(int k=0;k<4;k++){if(fabsf(P[k][0])>2.15f)in=false;st(0,P[k][0],.026f,P[k][1],p[k]);}if(in)vq(p,(u32[4]){c,c,c,c},G_DEPTH|G_ADD|G_NOWRITE);}}
}
void room_go(int s){float t=(s&3)*PI_F/2;float d=t-vw.tyaw;d-=2*PI_F*floorf(d/(2*PI_F)+.5f);vw.tyaw+=d;vw.st=s&3;vw.spin=false;}
static bool reading(void){return rd.it&&tab==TAB_READ&&vw.st==0&&!(pl.open&&pl.video);}
static void load_cover(Item*it,int page,int now){if(page==now)cover_want(it,false);else if(abs(page-now)>(plat_is_new?1:0)&&it->cover){tex_free(it->cover);it->cover=NULL;it->cover_state=0;}}
void room_tick(float dt,float cx,float cy){
	if(vw.spin){vw.tyaw+=dt*.32f;vw.tzoom=0;vw.full=false;}
	if(fabsf(cx)>0){vw.tyaw+=cx*dt*2.4f;if(!vw.full)vw.tzoom=0;vw.spin=false;}
	else if(!vw.spin){float n=roundf(vw.tyaw/(PI_F/2))*PI_F/2;if(vw.tzoom>0||fabsf(n-vw.tyaw)<.12f)vw.tyaw+=(n-vw.tyaw)*fminf(1,dt*6);}
	vw.st=((int)roundf(vw.tyaw/(PI_F/2))%4+4)%4;
	vw.yaw+=(vw.tyaw-vw.yaw)*fminf(1,dt*7);float tp=cy*.45f;vw.pitch+=(tp-vw.pitch)*fminf(1,dt*6);vw.zoom+=(vw.tzoom-vw.zoom)*fminf(1,dt*5);
	if(vw.st!=1&&!(reading()))vw.full=false;static Item*seen;if(!pl.open||!pl.video)seen=NULL;else if(pl.it!=seen&&vw.st==1){seen=pl.it;if(save.vfull&&!vw.spin){vw.full=true;vw.tzoom=1;}}vw.full_a=CLAMP(vw.full_a+(vw.full&&(vw.st!=1||pl.tex)?dt*5:-dt*5),0,1);covershow=CLAMP(covershow+(reading()?dt*4:-dt*4),0,1);
	int nb=kcount[K_BOOK]-kbad[K_BOOK],nc=kcount[K_COMIC]-kbad[K_COMIC];int b=CLAMP(sel[K_BOOK],0,nb>0?nb-1:0)/BOOKS_PER_CASE,c=CLAMP(sel[K_COMIC],0,nc>0?nc-1:0)/COMICS_PER_ROW;shelf_page=b;comic_page=c;
	for(int i=0;i<kcount[K_BOOK];i++){Item*it=lib_get(K_BOOK,i);float t=(i==sel[K_BOOK]&&tab==TAB_SHELF&&!ui_comics)?1:0;it->lift+=(t-it->lift)*fminf(1,dt*9);load_cover(it,i/BOOKS_PER_CASE,shelf_page);}
	for(int i=0;i<kcount[K_COMIC];i++){Item*it=lib_get(K_COMIC,i);float t=(i==sel[K_COMIC]&&tab==TAB_SHELF&&ui_comics)?1:0;it->lift+=(t-it->lift)*fminf(1,dt*9);load_cover(it,i/COMICS_PER_ROW,comic_page);}
	// then look through the rest of the shelf, unless a video needs the time
	if(!(pl.open&&pl.video&&!pl.paused))for(int i=0;i<nitems&&items[i].kind<=K_COMIC;i++)if(!items[i].readable&&!items[i].cover_state){cover_want(&items[i],true);break;}
}
// five books, face out, on each half shelf
static void slot_pos(int i,float*u,float*v){static const float V[4]={1.30f,1.30f,.95f,1.65f},U[4]={-1.08f,.12f,.12f,.12f};int h=i/5;*u=U[h]+(i%5)*.232f;*v=V[h];}
static void book_dim(Item*it,float*w,float*h){(void)it;*w=.2f;*h=.285f;}
#define SH(c) mulc(mixc(HEX(0x140b08),c,g),amb)
static void on_cover(const float o[3],const float r[3],const float d[3],float x,float y,float w,float h,float z,u32 c){float p[4][3],X[4]={x,x+w,x+w,x},Y[4]={y,y,y+h,y+h};for(int i=0;i<4;i++)for(int k=0;k<3;k++)p[i][k]=o[k]+r[k]*X[i]+d[k]*Y[i]+(k==2?z:0);quad3(NULL,G_DEPTH,p[0],p[1],p[2],p[3],0,0,0,0,c);}
static void cover_text(const float o[3],const float r[3],const float d[3],const char*s,float y,float maxh,float sc,u32 c){ // centred, wrapped to the 100 unit wide cover
	char ln[6][44];int n=0;const char*p=s;while(*p&&n<6){int len=0,br=0;const char*q=p;while(*q&&len<40){const char*z=q;utf8(&z);memcpy(ln[n]+len,q,z-q);len+=z-q;ln[n][len]=0;if(text_w(F16,ln[n])*sc>78){len-=z-q;ln[n][len]=0;if(br){ln[n][br]=0;len=br;}else if(sc>.5f){cover_text(o,r,d,s,y,maxh,sc*.88f,c);return;}break;}q=z;if(*q==' ')br=len;}if(!len)break;p+=len;while(*p==' ')p++;n++;}
	float lh=text_h(F16)*sc*.92f;if(n*lh>maxh&&sc>.5f){cover_text(o,r,d,s,y,maxh,sc*.8f,c);return;}y+=(maxh-n*lh)/2;for(int i=0;i<n;i++){float x=52-text_w(F16,ln[i])*sc/2,a[3],rr[3],dd[3];for(int k=0;k<3;k++){a[k]=o[k]+r[k]*x+d[k]*(y+i*lh)+(k==2?.004f:0);rr[k]=r[k]*sc;dd[k]=d[k]*sc;}text3(F16,a,rr,dd,0,c,ln[i],G_DEPTH|G_NOWRITE);}}
// a cover drawn by the app, for readable books that have no picture
static void made_cover(Item*it,float u,float v,float W,float H,float d0,float d1,float g){
	float a[3],b[3],c[3],r[3],d[3];st(0,u-W/2,v+H,d1,a);st(0,u+W/2,v+H,d1,b);st(0,u-W/2,v,d0,c);float K=100*H/W;for(int i=0;i<3;i++){r[i]=(b[i]-a[i])/100;d[i]=(c[i]-a[i])/K;}u32 k=it->color,gold=SH(HEX(0xe8c069)),pale=SH(mixc(k,HEX(0xf3e9d2),.22f));
	on_cover(a,r,d,0,0,100,K,0,SH(k));int m=(it->hash>>13)%3;float y=K*.56f;
	if(m==0)for(int i=0;i<4;i++)on_cover(a,r,d,8+i*0,y+6+i*11,84,5,.0012f,pale);else if(m==1)for(int i=0;i<5;i++)on_cover(a,r,d,14+i*15.5f,y+4+(i%2)*8,10,38-(i%2)*14,.0012f,pale);else for(int i=0;i<3;i++)on_cover(a,r,d,26+i*8,y+i*8,48-i*16,48-i*16,.0012f+i*.0008f,i==1?SH(k):pale);
	on_cover(a,r,d,0,0,5,K,.0014f,SH(mixc(k,HEX(0x000000),.35f)));on_cover(a,r,d,9,5,86,1.5f,.002f,gold);on_cover(a,r,d,9,K-6.5f,86,1.5f,.002f,gold);on_cover(a,r,d,9,5,1.5f,K-10,.002f,gold);on_cover(a,r,d,93.5f,5,1.5f,K-10,.002f,gold);
	cover_text(a,r,d,it->title,10,K*.42f,1.0f,SH(HEX(0xf7ecd0)));if(it->author[0])cover_text(a,r,d,it->author,K-28,18,.62f,SH(HEX(0xf7ecd0)));}
// only files that open get a place on the shelf, and only once their cover is ready
static bool on_shelf(Item*it){return it&&it->readable==1&&(it->cover_state==2||it->cover_state==4);}
static void ribbon(Item*it,float x,float top,float d){if(it->done)sq(NULL,G_DEPTH,0,x-.026f,top-.045f,x-.006f,top+.010f,d,d,0,0,HEX(0x5fbf72));else if(it->pos)sq(NULL,G_DEPTH,0,x-.026f,top-.045f,x-.006f,top+.010f,d,d,0,0,HEX(0xd8412f));}
static void draw_books(void){
	for(int i=0;i<BOOKS_PER_CASE;i++){Item*it=lib_get(K_BOOK,shelf_page*BOOKS_PER_CASE+i);if(!on_shelf(it))continue;float u,v,W,H;slot_pos(i,&u,&v);book_dim(it,&W,&H);if(it->cover){float as=(it->cu*tex_w(it->cover))/(it->cv*tex_h(it->cover));if(as<W/H)W=H*as;else H=W/as;}
		float g=.88f+.12f*it->lift,T=.045f,d0=.255f+it->lift*.10f,d1=d0-.022f;v+=it->lift*.012f;
		float p[8][3];st(0,u-W/2,v+H,d1,p[0]);st(0,u+W/2,v+H,d1,p[1]);st(0,u+W/2,v,d0,p[2]);st(0,u-W/2,v,d0,p[3]);st(0,u-W/2,v+H,d1-T,p[4]);st(0,u+W/2,v+H,d1-T,p[5]);st(0,u+W/2,v,d0-T,p[6]);st(0,u-W/2,v,d0-T,p[7]);
		u32 edge=SH(HEX(0xd9cba8)),sp=SH(mixc(it->color,HEX(0x000000),.35f));quad3(NULL,G_DEPTH,p[4],p[5],p[1],p[0],0,0,0,0,edge);quad3(NULL,G_DEPTH,p[1],p[5],p[6],p[2],0,0,0,0,edge);quad3(NULL,G_DEPTH,p[4],p[0],p[3],p[7],0,0,0,0,sp);
		if(it->cover)quad3(it->cover,G_DEPTH,p[0],p[1],p[2],p[3],0,0,it->cu,it->cv,SH(0xffffffff));}
	for(int i=0;i<BOOKS_PER_CASE;i++){Item*it=lib_get(K_BOOK,shelf_page*BOOKS_PER_CASE+i);if(!on_shelf(it))continue;float u,v,W,H;slot_pos(i,&u,&v);book_dim(it,&W,&H);float d0=.255f+it->lift*.10f,d1=d0-.022f;v+=it->lift*.012f;if(!it->cover)made_cover(it,u,v,W,H,d0,d1,.88f+.12f*it->lift);else{float as=(it->cu*tex_w(it->cover))/(it->cv*tex_h(it->cover));if(as<W/H)W=H*as;else H=W/as;}ribbon(it,u+W/2,v+H,d1+.005f);}
}
static void draw_comics(void){
	for(int i=0;i<COMICS_PER_ROW;i++){Item*it=lib_get(K_COMIC,comic_page*COMICS_PER_ROW+i);if(!on_shelf(it))continue;float W=.265f,H=.375f,u=-1.02f+i*.34f,v=.50f+it->lift*.02f,d0=.265f+it->lift*.09f,d1=.20f+it->lift*.07f;if(it->cover){float as=(it->cu*tex_w(it->cover))/(it->cv*tex_h(it->cover));if(as<W/H)W=H*as;else H=W/as;}
		float g=.86f+.14f*it->lift;sq(NULL,G_DEPTH,0,u-W/2-.004f,v-.004f,u+W/2+.004f,v+H+.004f,d0-.003f,d1-.003f,0,0,SH(HEX(0xefe6cf)));
		if(it->cover)sq(it->cover,G_DEPTH,0,u-W/2,v,u+W/2,v+H,d0,d1,it->cu,it->cv,SH(0xffffffff));else made_cover(it,u,v,W,H,d0,d1,g);ribbon(it,u+W/2,v+H,d1+.005f);}
	sq(NULL,G_DEPTH,0,-1.2f,.518f,1.2f,.533f,.306f,.306f,0,0,HEX(0xa97c35));}
static void glow(int k,float u,float v,float d,float w,float h,float s,u32 c){if(save.plain)return;float i[4][3],o[4][3];st(k,u-w,v+h,d,i[0]);st(k,u+w,v+h,d,i[1]);st(k,u+w,v-h,d,i[2]);st(k,u-w,v-h,d,i[3]);st(k,u-w-s,v+h+s,d,o[0]);st(k,u+w+s,v+h+s,d,o[1]);st(k,u+w+s,v-h-s,d,o[2]);st(k,u-w-s,v-h-s,d,o[3]);Vtx q[24];int n=0;u32 z=c&0xffffff;for(int a=0;a<4;a++){int b=(a+1)&3;Vtx p[4]={{i[a][0],i[a][1],i[a][2],0,0,c},{i[b][0],i[b][1],i[b][2],0,0,c},{o[b][0],o[b][1],o[b][2],0,0,z},{o[a][0],o[a][1],o[a][2],0,0,z}};q[n++]=p[0];q[n++]=p[1];q[n++]=p[2];q[n++]=p[0];q[n++]=p[2];q[n++]=p[3];}batch_end();gfx_draw(NULL,G_DEPTH|G_ADD|G_NOWRITE,q,n);}
static void t3(int k,Font*f,float u,float v,float d,float s,u32 c,const char*fmt,...)__attribute__((format(printf,8,9)));
#include <stdarg.h>
static void t3(int k,Font*f,float u,float v,float d,float s,u32 c,const char*fmt,...){char b[128];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);float o[3],p[3],r[3],dn[3]={0,-s,0};st(k,u,v,d,o);st(k,u+s,v,d,p);for(int i=0;i<3;i++)r[i]=p[i]-o[i];text3(f,o,r,dn,0,c,b,G_DEPTH|G_NOWRITE);}
static void subs3(float V,float W,float H,float D){const char*t=pl.open?subs_at(player_pos()):NULL;if(!t)return;static char L[4][128];Font*f=save.subsize?F28:F16;float s=save.subsize?.0028f:.0036f,lh=text_h(f)*s*.94f;int n=text_wrap(f,t,(W*2-.08f)/s,L,4);for(int i=0;i<n;i++){float w=text_w(f,L[i])*s,y=V-H+.022f+(n-i)*lh;sq(NULL,G_DEPTH|G_NOWRITE,1,-w/2-.02f,y-lh,w/2+.02f,y,D+.004f,D+.004f,0,0,alpha(HEX(0x08080c),.74f));t3(1,f,-w/2,y+.004f,D+.007f,s,HEX(0xffffff),"%s",L[i]);}}
static void subs2(float a){const char*t=pl.open?subs_at(player_pos()):NULL;if(!t)return;static char L[4][128];Font*f=save.subsize?F28:F16;float k=save.subsize?.82f:1,lh=floorf(text_h(f)*k);int n=text_wrap(f,t,384/k,L,4);for(int i=0;i<n;i++){float w=text_w(f,L[i])*k,x=floorf(200-w/2),y=236-(n-i)*lh;rect(x-6,y,w+12,lh,alpha(HEX(0x08080c),.74f*a));float o[3]={x,y,0},r[3]={k,0,0},d[3]={0,k,0};text3(f,o,r,d,0,alpha(HEX(0xffffff),a),L[i],0);}}
// A tape winding: the picture is cut into strips that slip sideways, with bands of noise rolling through and the deck's own writing on top.
static u32 rn(u32 x){x^=x<<13;x^=x>>17;x^=x<<5;x*=2654435761u;return x^(x>>15);}
typedef struct{bool flat;float x,y,w,h,V,D,a;}Pane; // where it goes: pixels, or the TV in the room
static void pane(const Pane*p,Tex*t,int layer,float x0,float y0,float x1,float y1,float u0,float v0,float u1,float v1,u32 c){
	if(p->flat){float X=p->x+x0*p->w,Y=p->y+y0*p->h,W=(x1-x0)*p->w,H=(y1-y0)*p->h;c=alpha(c,p->a);if(t)image(t,X,Y,W,H,u0,v0,u1,v1,c);else rect(X,Y,W,H,c);return;}
	float a[3],b[3],e[3],f[3],d=p->D+layer*.003f,l=p->x+x0*p->w,r=p->x+x1*p->w,hi=p->V-(p->y+y0*p->h),lo=p->V-(p->y+y1*p->h);st(1,l,hi,d,a);st(1,r,hi,d,b);st(1,r,lo,d,e);st(1,l,lo,d,f);quad3(t,layer?G_DEPTH|G_NOWRITE:G_DEPTH,a,b,e,f,u0,v0,u1,v1,c);}
static void tape(const Pane*pic,const Pane*all){
	const int N=24;u32 fr=(u32)(app_t*24);float dir=pl.fxdir<0?-1:1,b[2];for(int i=0;i<2;i++){b[i]=fmodf(app_t*(.9f+.35f*i)*dir+i*.47f,1.3f);if(b[i]<0)b[i]+=1.3f;b[i]-=.15f;}
	if(pl.tex){float U=(pl.vw-.5f)/tex_w(pl.tex),T=(pl.vh-.5f)/tex_h(pl.tex);for(int i=0;i<N;i++){float y=(i+.5f)/N,s=.5f+.12f*sinf(y*9+app_t*31)+((rn(fr*31+i)&255)/255.f-.5f)*.18f;for(int k=0;k<2;k++){float q=1-fabsf(y-b[k])/.09f;if(q>0)s+=(k?-1:1)*q*.9f;}s=CLAMP(s,0,1)*.09f;pane(pic,pl.tex,0,0,(float)i/N,1,(float)(i+1)/N,U*s,T*i/N,U*(s+.91f),T*(i+1)/N,HEX(0xe6ebf5));}}
	else pane(all,NULL,0,0,0,1,1,0,0,0,0,HEX(0x0a1236));
	for(int k=0;k<2;k++)for(int i=0;i<26;i++){u32 r=rn(fr*977+k*131+i*7+1);float y=b[k]+((r&255)/255.f-.5f)*.15f,x=((r>>8)&255)/255.f*1.1f-.1f,w=.03f+((r>>16)&255)/255.f*.24f,g=.35f+(r>>24)/255.f*.6f;if(y<0||y>.985f)continue;pane(all,NULL,1,fmaxf(0,x),y,fminf(1,x+w),y+.012f,0,0,0,0,alpha(HEX(0xf4f6ff),g));}
	for(int i=0;i<10;i++){u32 r=rn(fr*577+i*13+5);float y=(r&1023)/1023.f*.98f,x=((r>>10)&255)/255.f*.96f;pane(all,NULL,1,x,y,x+.012f+.03f*((r>>20)&3)/3,y+.008f,0,0,0,0,alpha(HEX(0xffffff),.7f));} // dropouts
	float in=pl.fxlen-pl.fx;int sec=(int)(in*(pl.fxload?997:311));char c[24];if(!pl.fxload){double p=player_pos();sec=(int)p;}snprintf(c,sizeof c,"%d:%02d:%02d",sec/3600%10,sec/60%60,sec%60);const char*w=pl.fxdir<0?"REW":"FWD";u32 ink=HEX(0xf6f8ff);
	for(int i=0;i<2;i++)for(int s=0;s<7;s++){float x=.055f+i*.045f,q=pl.fxdir<0?(s+1)/7.f:1-s/7.f;pane(all,NULL,2,x+s*.0062f,.125f-.045f*q,x+(s+1)*.0062f,.125f+.045f*q,0,0,0,0,ink);}
	if(all->flat){text(F28,all->x+all->w*.165f,14,alpha(ink,all->a),w);text(F16,376-text_w(F16,c),211,alpha(ink,all->a),c);}else{t3(1,F28,all->x+all->w*.165f,all->V-all->y-all->h*.125f+.040f,all->D+.008f,.0031f,ink,"%s",w);t3(1,F16,all->x+all->w*.95f-text_w(F16,c)*.0036f,all->V-all->y-all->h*.94f+.06f,all->D+.008f,.0036f,ink,"%s",c);}}
static void draw_tv(void){const float V=1.135f,W=.64f,H=.36f,D=.246f;
	if(pl.open&&pl.video&&pl.fx>0){float a=(float)pl.vw/pl.vh,w=W,h=W/a;if(h>H){h=H;w=H*a;}sq(NULL,G_DEPTH,1,-W,V-H,W,V+H,D-.002f,D-.002f,0,0,HEX(0x050507));Pane p={false,-w,-h,2*w,2*h,V,D,1},q={false,-W,-H,2*W,2*H,V,D,1};tape(&p,&q);glow(1,0,V,.02f,.68f,.38f,.42f,alpha(HEX(0xbcd4ff),.10f+.05f*((rn((u32)(app_t*24))&7)/7.f)));}
	else if(pl.open&&pl.video&&pl.tex){float a=(float)pl.vw/pl.vh,w=W,h=W/a;if(h>H){h=H;w=H*a;}sq(NULL,G_DEPTH,1,-W,V-H,W,V+H,D-.002f,D-.002f,0,0,HEX(0x050507));sq(pl.tex,G_DEPTH,1,-w,V-h,w,V+h,D,D,(pl.vw-.5f)/tex_w(pl.tex),(pl.vh-.5f)/tex_h(pl.tex),0xffffffff);if(!pl.paused)glow(1,0,V,.02f,.68f,.38f,.42f,alpha(HEX(0xbcd4ff),.13f+.02f*sinf(app_t*7)));if(pl.paused){sq(NULL,G_DEPTH,1,-.09f,V-.08f,-.03f,V+.08f,D+.004f,D+.004f,0,0,HEX(0xf3e9d2));sq(NULL,G_DEPTH,1,.03f,V-.08f,.09f,V+.08f,D+.004f,D+.004f,0,0,HEX(0xf3e9d2));}subs3(V,W,H,D);}
	else{ // a small logo drifting over a dark screen
		sq(NULL,G_DEPTH,1,-W,V-H,W,V+H,D,D,0,0,HEX(0x0a1226));const char*m=kcount[K_VIDEO]+kcount[K_MOVIE]?NULL:"Add an MP4 to watch";const float h=.085f,w=h*390/256;float x=sinf(app_t*.37f)*(W-w-.05f),y=V+(m?.03f:0)+sinf(app_t*.53f)*(H-h-(m?.08f:.05f));
		if(logo)sq(logo,G_DEPTH|G_NOWRITE,1,x-w,y-h,x+w,y+h,D+.004f,D+.004f,389.5f/512,255.5f/256,0xffffffff);else t3(1,F16,x-text_w(F16,"MII-DIA CENTER")*.0035f/2,y,D+.004f,.0035f,HEX(0xfff6df),"MII-DIA CENTER");
		if(m)t3(1,F16,-text_w(F16,m)*.0032f/2,V-H+.075f,D+.004f,.0032f,HEX(0x8fa3c8),"%s",m);glow(1,0,V,.02f,.68f,.38f,.30f,alpha(HEX(0x5a78c8),.05f));}
}
static void fan(int k,float u,float v,float d,float r,float rot,int n,u32 c0,u32 c1,bool flat,Tex*t,float tu,float tv){batch_end();Vtx q[96];int m=0;for(int i=0;i<n;i++){float a=rot+2*PI_F*i/n,b=rot+2*PI_F*(i+1)/n;float p[3][3];if(flat){st(k,u,v,d,p[0]);st(k,u+cosf(a)*r,v,d+sinf(a)*r,p[1]);st(k,u+cosf(b)*r,v,d+sinf(b)*r,p[2]);}else{st(k,u,v,d,p[0]);st(k,u+cosf(a)*r,v+sinf(a)*r,d,p[1]);st(k,u+cosf(b)*r,v+sinf(b)*r,d,p[2]);}u32 c=(i&1)?c0:c1;float A=a-rot,B=b-rot;q[m++]=(Vtx){p[0][0],p[0][1],p[0][2],tu/2,tv/2,c};q[m++]=(Vtx){p[1][0],p[1][1],p[1][2],tu/2*(1+cosf(A)*.98f),tv/2*(1+sinf(A)*.98f),c};q[m++]=(Vtx){p[2][0],p[2][1],p[2][2],tu/2*(1+cosf(B)*.98f),tv/2*(1+sinf(B)*.98f),c};}gfx_draw(t,G_DEPTH,q,m);}
static float spin_a,arm;
static void draw_music(void){bool on=pl.open&&!pl.video,go=on&&!pl.paused;static float lt;float dt=CLAMP(app_t-lt,0,.1f);lt=app_t;if(go)spin_a-=dt*3.49f;arm+=((on?1:0)-arm)*fminf(1,dt*3);float U=-.07f,D=.27f,V=.822f;
	fan(2,U,V,D,.152f,spin_a,24,HEX(0x15151a),HEX(0x1d1d24),true,NULL,0,0);
	for(int s=0;s<2;s++){float a=.7f+s*PI_F;float p0[3],p1[3],p2[3];st(2,U,V+.001f,D,p0);st(2,U+cosf(a)*.15f,V+.001f,D+sinf(a)*.15f,p1);st(2,U+cosf(a+.35f)*.15f,V+.001f,D+sinf(a+.35f)*.15f,p2);batch_end();u32 c=alpha(HEX(0xffe2b0),.16f);Vtx q[3]={{p0[0],p0[1],p0[2],0,0,c&0xffffff},{p1[0],p1[1],p1[2],0,0,c},{p2[0],p2[1],p2[2],0,0,c}};gfx_draw(NULL,G_DEPTH|G_ADD|G_NOWRITE,q,3);}
	u32 lc=on?pl.it->color:HEX(0xc2492f);bool art=on&&art_tex;fan(2,U,V+.002f,D,.055f,spin_a,12,art?0xffffffff:lc,art?0xffffffff:mixc(lc,0xffffffff,.25f),true,art?art_tex:NULL,art_u,art_v);fan(2,U,V+.003f,D,.006f,0,8,HEX(0xd0d0d0),HEX(0xd0d0d0),true,NULL,0,0);
	{float pu=.155f,pd=.15f,L=.235f,a=PI_F*.5f+.05f+arm*(.42f+.28f*(float)(on&&pl.dur>0?player_pos()/pl.dur:0)),eu=pu+cosf(a)*L,ed=pd+sinf(a)*L,y0=.852f,y1=.852f-arm*.022f,nx=-sinf(a)*.005f,nd=cosf(a)*.005f;float p[4][3];st(2,pu+nx,y0,pd+nd,p[0]);st(2,eu+nx,y1,ed+nd,p[1]);st(2,eu-nx,y1,ed-nd,p[2]);st(2,pu-nx,y0,pd-nd,p[3]);quad3(NULL,G_DEPTH,p[0],p[1],p[2],p[3],0,0,0,0,HEX(0xd9d4c8));nx*=2.6f;nd*=2.6f;float cu=cosf(a)*.03f,cd=sinf(a)*.03f;st(2,eu+nx,y1-.002f,ed+nd,p[0]);st(2,eu+nx+cu,y1-.006f,ed+nd+cd,p[1]);st(2,eu-nx+cu,y1-.006f,ed-nd+cd,p[2]);st(2,eu-nx,y1-.002f,ed-nd,p[3]);quad3(NULL,G_DEPTH,p[0],p[1],p[2],p[3],0,0,0,0,HEX(0x2a2a30));}
	for(int i=0;i<16;i++){int n=(int)(pl.level[i]*8+.5f);if(!on)n=0;for(int j=0;j<8;j++){float u=.372f+i*.0225f,v=.742f+j*.0125f;u32 c=j<5?HEX(0x5fd3a0):j<7?HEX(0xe8c069):HEX(0xe2583c);sq(NULL,G_DEPTH,2,u,v,u+.018f,v+.009f,.427f,.427f,0,0,j<n?c:mixc(c,HEX(0x0c0c10),.85f));}}
	float beat=on?(pl.level[0]+pl.level[1])*.5f:0;for(int s=-1;s<=1;s+=2){fan(2,s*1.22f,.36f,.434f+beat*.012f,.066f+beat*.022f,0,14,HEX(0x2c2d34),HEX(0x2c2d34),false,NULL,0,0);fan(2,s*1.22f,.70f,.434f+beat*.008f,.050f+beat*.014f,0,14,HEX(0x2c2d34),HEX(0x2c2d34),false,NULL,0,0);}
	// framed sleeve
	float P=.034f;if(art){float w=.32f,h=.32f;if(art_u>art_v)h*=art_v/art_u;else w*=art_u/art_v;sq(art_tex,G_DEPTH,2,-w,1.56f-h,w,1.56f+h,P,P,art_u,art_v,0xffffffff);}
	else{u32 c=on?pl.it->color:HEX(0x27376b);sq(NULL,G_DEPTH,2,-.32f,1.24f,.32f,1.88f,P,P,0,0,c);u32 h=on?pl.it->hash:7;for(int i=0;i<5;i++){float r=.27f-i*.05f+(go?pl.level[i*3]*.03f:0);u32 q=mixc(c,(i&1)?HEX(0xf3e9d2):HEX(0xe0a42e),.25f+.15f*((h>>i)&3));fan(2,((int)(h>>(i*3)&7)-3.5f)*.012f,1.60f,P+.002f+i*.0015f,r,app_t*.15f*((i&1)?1:-1),16,q,mixc(q,c,.12f),false,NULL,0,0);}
		if(on){char t[40];snprintf(t,sizeof t,"%.38s",pl.name);float s=.0026f,w=text_w(F16,t)*s;if(w>.6f)s*=.6f/w;sq(NULL,G_DEPTH,2,-.32f,1.24f,.32f,1.32f,P+.011f,P+.011f,0,0,HEX(0x15151a));t3(2,F16,-text_w(F16,t)*s/2,1.312f,P+.014f,s,HEX(0xf3e9d2),"%s",t);}}
}
static void draw_arcade(void){float W=.285f,U=-.95f;float o[3],a[3],b[3];st(3,U-W,1.605f,.335f,o);st(3,U+W,1.605f,.335f,a);st(3,U-W,1.075f,.298f,b);float r[3],d[3];for(int i=0;i<3;i++){r[i]=(a[i]-o[i])/320;d[i]=(b[i]-o[i])/208;}game_snap3(o,r,d);
	{char g[24];const char*n=game_names[game_id];int i=0;for(;n[i]&&i<23;i++)g[i]=n[i]>='a'&&n[i]<='z'?n[i]-32:n[i];g[i]=0;t3(3,F28,U-text_w(F28,g)*.0027f/2,1.873f,.46f,.0027f,HEX(0x5d2160),"%s",g);}
	float D=.036f;u32 ch=HEX(0xe9ecdf),y=HEX(0xf0cf73);int nb=0,nc=0;for(int i=0;i<nitems;i++)if(items[i].done){if(items[i].kind==K_BOOK)nb++;if(items[i].kind==K_COMIC)nc++;}
	t3(3,F28,-.02f,1.95f,D,.0042f,y,"MY COUNT");sq(NULL,G_DEPTH|G_NOWRITE,3,-.02f,1.805f,1.22f,1.810f,D,D,0,0,alpha(ch,.6f));
	t3(3,F28,-.02f,1.79f,D,.0040f,ch,"Books");t3(3,F28,1.22f-text_w(F28,"00000")*.004f,1.79f,D,.0040f,y,"%5d",save.books);t3(3,F28,-.02f,1.64f,D,.0040f,ch,"Comics");t3(3,F28,1.22f-text_w(F28,"00000")*.004f,1.64f,D,.0040f,y,"%5d",save.comics);
	t3(3,F16,-.02f,1.44f,D,.0040f,alpha(ch,.8f),"Finished here: %d books, %d comics",nb,nc);
	int n=save.books+save.comics;if(n>60)n=60;for(int i=0;i<n;i++){float u=0+(i/5)*.1f+(i%5)*.017f,v=1.335f;if(i%5==4){float p[4][3];st(3,u-.075f,v-.095f,D,p[0]);st(3,u-.004f,v-.02f,D,p[1]);st(3,u-.004f,v-.013f,D,p[2]);st(3,u-.075f,v-.088f,D,p[3]);quad3(NULL,G_DEPTH|G_NOWRITE,p[0],p[1],p[2],p[3],0,0,0,0,ch);}else sq(NULL,G_DEPTH|G_NOWRITE,3,u,v-.11f,u+.006f,v,D,D,0,0,ch);}
}
static const float ID[12]={1,0,0,0,0,1,0,0,0,0,1,0};
static void leaf3(int p,float x0,float ang,float w,float h,float z){ // a page hinged at x0; ang 0 = lying to the right, PI = to the left
	float c=cosf(ang),s=sinf(ang);float a[3]={x0,h/2,z},b[3]={x0+c*w,h/2,z+s*w*.6f},e[3]={x0+c*w,-h/2,z+s*w*.6f},f[3]={x0,-h/2,z};bool left=c<0;float*A=left?b:a,*B=left?a:b,*C=left?f:e,*D=left?e:f;u32 pap=mixc(HEX(0xf4ead3),HEX(0x8a7a62),fabsf(s)*.5f);
	if(rd.is_text){quad3(NULL,G_DEPTH,A,B,C,D,0,0,0,0,pap);float W=fabsf(c)*w;if(p<0||W<w*.5f)return;float k=h/452;for(int i=0;i<2;i++){if(p+i>=rd.npg)break;float o[3]={A[0]+16*k*fabsf(c),A[1]-(20+i*(RD_H+16))*k,z+.004f+(left?s*w*.6f:0)},r[3]={k*fabsf(c),0,0},d[3]={0,-k,0};if(p+i==rd.cur){float q0[3]={o[0]-8*k,o[1]+4*k,z+.002f},q1[3]={o[0]+(RD_W+8)*k,o[1]+4*k,z+.002f},q2[3]={q1[0],o[1]-(RD_H+6)*k,z+.002f},q3[3]={q0[0],q2[1],z+.002f};if(s<.01f)quad3(NULL,G_DEPTH,q0,q1,q2,q3,0,0,0,0,HEX(0xfbf5e3));}reader_draw_page3(p+i,o,r,d,0,0,G_DEPTH|G_NOWRITE);}}
	else{quad3(NULL,G_DEPTH,A,B,C,D,0,0,0,0,pap);PageTex*t=p>=0?reader_tex(p):NULL;if(t){float pw=w,ph=h,as=(float)t->w/t->h;(void)pw;if(as<w/h)pw=h*as;else ph=w/as;float k=pw/w,y=ph/2;float o=x0,e2=x0+c*w*k;float l=left?e2:o,r=left?o:e2;float zl=z+.003f+(left?s*w*.6f:0),zr=z+.003f+(left?0:s*w*.6f);float P[4][3]={{l,y,zl},{r,y,zr},{r,-y,zr},{l,-y,zl}};quad3(t->tex,G_DEPTH,P[0],P[1],P[2],P[3],0,0,(t->w-.5f)/tex_w(t->tex),(t->h-.5f)/tex_h(t->tex),mixc(0xffffffff,HEX(0x8a7a62),fabsf(s)*.5f));}}}
static void draw_open_book(void){batch_end();gfx_mtx(ID);float q=.4f;float A[3]={-q,q,-.3f},B[3]={q,q,-.3f},C[3]={q,-q,-.3f},D[3]={-q,-q,-.3f};quad3(NULL,0,A,B,C,D,0,0,0,0,alpha(HEX(0x0b0a10),.55f*covershow));
	float z=-1.14f-(1-covershow)*.8f,h=.94f,w=rd.is_text?h*328/452:h*.68f;if(!rd.is_text){PageTex*t=reader_tex(rd.cur);if(t)w=CLAMP(h*t->w/t->h,.3f,.84f);}
	batch_end();float bob=sinf(app_t*1.1f)*.006f;float m[12]={1,0,0,0,0,cosf(.06f),-sinf(-.06f)*0,bob,0,0,1,0};gfx_mtx(m);
	float e=.018f;float c0[3]={-w-e,h/2+e,z-.014f},c1[3]={w+e,h/2+e,z-.014f},c2[3]={w+e,-h/2-e,z-.014f},c3[3]={-w-e,-h/2-e,z-.014f};quad3(NULL,G_DEPTH,c0,c1,c2,c3,0,0,0,0,rd.it->color);
	int n=rd.is_text?4:2,l=rd.is_text?(rd.cur&~3):((rd.cur+1)&~1)-1,r=l+n/2;static int pl_=-2,prev=-2;static float turn;if(l!=pl_){if(pl_!=-2&&abs(l-pl_)==n){prev=pl_;turn=1;}pl_=l;}
	if(turn>0){static float lt;float dt=CLAMP(app_t-lt,0,.05f);lt=app_t;turn=fmaxf(0,turn-dt*2.6f);bool fwd=prev<l;float a=PI_F*(fwd?1-turn:turn);leaf3(fwd?prev:l,0,PI_F,w,h,z);leaf3(fwd?r:prev+n/2,0,0,w,h,z);int pg=fwd?(a<PI_F/2?prev+n/2:l):(a<PI_F/2?r:prev);leaf3(pg,0,a,w,h,z+.006f);}
	else{leaf3(l,0,PI_F,w,h,z);leaf3(r,0,0,w,h,z);}
	batch_end();Vtx v[6];float g=.05f;u32 k=alpha(HEX(0x3a2c22),.45f),k0=k&0xffffff;Vtx s[2][4]={{{-g,h/2,z+.008f,0,0,k0},{0,h/2,z+.008f,0,0,k},{0,-h/2,z+.008f,0,0,k},{-g,-h/2,z+.008f,0,0,k0}},{{0,h/2,z+.008f,0,0,k},{g,h/2,z+.008f,0,0,k0},{g,-h/2,z+.008f,0,0,k0},{0,-h/2,z+.008f,0,0,k}}};if(turn<=0)for(int i=0;i<2;i++){v[0]=s[i][0];v[1]=s[i][1];v[2]=s[i][2];v[3]=s[i][0];v[4]=s[i][2];v[5]=s[i][3];gfx_draw(NULL,G_DEPTH|G_NOWRITE,v,6);}
}
// While files come in over Wi-Fi the room isn't drawn at all: a plain list of the transfer takes its place, and the time goes to the network.
void incoming_draw(int e){
	const u32 bg=HEX(0x0a1226),box=HEX(0x16213d),ink=HEX(0xf3e9d2),mute=HEX(0x8fa3c8),gold=HEX(0xe0a42e);gfx_target(e,bg);gfx_ortho();char a[24],b[24],t[160];bool on=wifi_part>=0;
	text(F16,12,8,ink,on?"Receiving files":wifi_wait&&wifi_busy()?"Waiting for the next file":"Ready for files");text(F12,388-text_w(F12,wifi_addr),11,mute,wifi_addr);
	rrect(10,34,380,72,9,box);if(on){long left=wi.left,all=wi.total;float p=CLAMP(wifi_part,0,1);text_fit(F16,22,40,300,ink,wi.name);snprintf(t,sizeof t,"%d%%",(int)(p*100));text(F16,378-text_w(F16,t),40,gold,t);rrect(22,64,356,12,6,bg);rrect(22,64,fmaxf(12,356*p),12,6,gold);
		size_text(a,24,all-left);size_text(b,24,all);snprintf(t,sizeof t,"%s of %s",a,b);text(F12,22,83,mute,t);float v=wi.rate;if(v>1){size_text(a,24,v);int s=left/v;if(s<90)snprintf(b,24,"%d s left",s);else snprintf(b,24,"%d min left",(s+30)/60);snprintf(t,sizeof t,"%s a second, %s",a,b);text(F12,378-text_w(F12,t),83,mute,t);}}
	else{text(F16,22,44,ink,wifi_wait&&wifi_busy()?"The next file is being prepared":wifi_got?"All caught up":"Nothing has come yet");text(F12,22,72,mute,wifi_got?"Send more any time, or tap Done.":"Send from the website, or open the address above.");}
	int more=on||wifi_busy()?wifi_wait:0;if(more)snprintf(t,sizeof t,"Next in line: %d",more);else snprintf(t,sizeof t,"Next in line: nothing");text(F12,14,114,gold,t);snprintf(t,sizeof t,"Arrived: %d",wifi_got);text(F12,208,114,gold,t);
	int n=more<wi.nnext?more:wi.nnext;for(int i=0;i<n;i++)text_fit(F12,14,131+i*17,180,i?mute:ink,wi.next[i]);for(int i=0;i<wi.nlog;i++){icon(IC_TICK,206,131+i*17,13,HEX(0x7fc98a));text_fit(F12,223,131+i*17,165,ink,wi.log[i]);}
	size_text(a,24,wi.room);snprintf(t,sizeof t,"%s free",a);text(F12,14,221,mute,t);const char*q="You can close the lid while files arrive.";text(F12,388-text_w(F12,q),221,mute,q);batch_end();}
void room_draw(int e){
	gfx_target(e,HEX(0x120d10));
	if(vw.full_a<1){float sl=gfx_slider(),iod=(e==SCR_LEFT?-1:1)*sl*.045f;if(!save.room)gfx_persp(50,iod);
		// camera: the middle of the room, gliding toward the station when zoomed
		static const float N[4][3]={{0,1.29f,0},{0,1.13f,0},{0,1.05f,0},{.1f,1.28f,0}};float zu=0,zv=1.3f,zd=1.2f;int s=vw.st;
		if(s==0){if(ui_comics){zu=-1.02f+(sel[K_COMIC]%COMICS_PER_ROW)*.34f;zv=.72f;zd=1.25f;}else{float w,h;Item*it=lib_get(K_BOOK,sel[K_BOOK]);slot_pos(sel[K_BOOK]%BOOKS_PER_CASE,&zu,&zv);if(it)book_dim(it,&w,&h);zv+=.14f;zd=1.0f;}zu=CLAMP(zu,-.8f,.8f);}
		if(s==1){zv=1.135f;zd=1.06f;}if(s==2){zv=1.34f;zd=1.28f;}if(s==3){if(tab==TAB_PLAY){zu=-.95f;zv=1.38f;zd=1.22f;}else{zu=.6f;zv=1.55f;zd=1.35f;}}
		static float cu,cv,cd=2.2f,ct;static float last;float dt=CLAMP(app_t-last,0,.1f);last=app_t;float k=fminf(1,dt*7);cu+=(zu-cu)*k;cv+=(zv-cv)*k;cd+=(zd-cd)*k;ct+=(N[s][1]-ct)*k;
		float zk=vw.zoom,p[3];st(s,cu,cv,cd,p);float bk=.32f*(1-zk);eye[0]=p[0]*zk-sinf(vw.yaw)*bk;eye[1]=1.32f+(p[1]-1.32f)*zk;eye[2]=p[2]*zk+cosf(vw.yaw)*bk;float pt=vw.pitch+(1-zk)*atanf((ct-1.32f)/1.9f)*1.0f;
		if(s==2)pt+=-.30f*zk;float yw=vw.yaw;
		// the pictures are right from one place only, so the eye stays there: stepping closer turns toward the thing and narrows the view
		if(save.room){float at[2]={cu,cv+cd*tanf(s==2?-.30f:0)},l=sqrtf(R*R+at[0]*at[0]);yw+=zk*atanf(at[0]/R);pt=vw.pitch+(1-zk)*atanf((ct-1.32f)/1.9f)+zk*atanf((at[1]-1.32f)/l);eye[0]=eye[2]=0;eye[1]=1.32f;float t=.4663f*(1.145f+(cd/l*1.06f-1.145f)*zk);gfx_persp(2*atanf(t)*180/PI_F,iod);}
		float cy=cosf(yw),sy=sinf(yw),cp=cosf(pt),sp=sinf(pt);
		float X[3]={cy,0,sy},F[3]={sy*cp,sp,-cy*cp},U[3]={-sy*sp,cp,cy*sp};float m[12];for(int i=0;i<3;i++){m[i]=X[i];m[4+i]=U[i];m[8+i]=-F[i];fw_[i]=F[i];}
		for(int r=0;r<3;r++)m[r*4+3]=-(m[r*4]*eye[0]+m[r*4+1]*eye[1]+m[r*4+2]*eye[2]);gfx_mtx(m);
		if(save.room){bool sky=sun.on&&cosf(yw)>-.75f;if(sky)draw_sky();for(int i=0;i<5;i++)if(rt[i]&&(i==4||cosf(yw-i*PI_F/2)>-.4f)){if(sun.on)gfx_draw_mix(ps_[i],rt[i],sun.day>.004f?rd_[i]:NULL,sun.day,amb,!i&&sky?0:G_OPAQUE);else gfx_draw_static(ps_[i],rt[i],G_OPAQUE);}if(sky)draw_beams();}
		else for(int i=0;i<4;i++)if(rt[i]){if(sun.on)gfx_draw_mix(rs[i],rt[i],sun.day>.004f?rd_[i]:NULL,sun.day,amb,G_DEPTH);else gfx_draw_static(rs[i],rt[i],G_DEPTH);}
		if(!save.room&&sun.on&&cosf(vw.yaw)>-.75f){draw_sky();draw_beams();}
		#define SEES(k) (cosf(vw.yaw-(k)*PI_F/2)>-.35f)
		if(SEES(0)){draw_books();draw_comics();}if(SEES(1))draw_tv();if(SEES(2))draw_music();if(SEES(3))draw_arcade();
		if(covershow>.01f&&rd.it)draw_open_book();batch_end();}
	if(vw.full_a>0){gfx_ortho();u32 a=alpha(0xffffffff,vw.full_a);rect(0,0,400,240,alpha(HEX(0x000000),vw.full_a));
		if(vw.st==1&&pl.tex){float s=fminf(400.f/pl.vw,240.f/pl.vh),w=pl.vw*s,h=pl.vh*s;if(fabsf(s-1)<.02f){w=pl.vw;h=pl.vh;}w=roundf(w);h=roundf(h);if(pl.fx>0){Pane p={true,floorf((400-w)/2),floorf((240-h)/2),w,h,0,0,vw.full_a},q={true,0,0,400,240,0,0,vw.full_a};tape(&p,&q);}else image(pl.tex,floorf((400-w)/2),floorf((240-h)/2),w,h,0,0,(pl.vw-.25f)/tex_w(pl.tex),(pl.vh-.25f)/tex_h(pl.tex),a);if(pl.paused&&pl.fx<=0)icon(IC_PAUSE,186,106,28,alpha(HEX(0xf3e9d2),vw.full_a*.85f));subs2(vw.full_a);}
		else if(rd.it&&rd.panel>=0)panel_draw(400,240,vw.full_a);else if(rd.it){PageTex*t=rd.is_text?NULL:reader_tex(rd.cur);if(t){float s=400.f/t->w,h=t->h*s;float b=320.f*rd.zoom/t->w,range=fmaxf(1,t->h*b-208);float y=h>240?-(h-240)*CLAMP(rd.sy/range,0,1):(240-h)/2;image(t->tex,0,y,400,h,0,0,(t->w-.5f)/tex_w(t->tex),(t->h-.5f)/tex_h(t->tex),a);}}
		batch_end();}
	if(tab==TAB_SHELF&&vw.st==0&&!vw.spin&&fabsf(vw.yaw-vw.tyaw)<.2f){Item*it=lib_get(ui_comics?K_COMIC:K_BOOK,sel[ui_comics?K_COMIC:K_BOOK]);if(it&&it->readable!=2){gfx_ortho();float w=text_w(F12,it->title);if(w>330)w=330;rrect(200-w/2-10,214,w+20,20,10,alpha(HEX(0x10282b),.88f));text_fit(F12,200-w/2,217,w+1,HEX(0xf3e9d2),it->title);batch_end();}}
	if(save.meter){static float fps;static int n;if(e==SCR_LEFT){n++;double t=plat_time();static double last;if(t-last>=1){fps=n/(t-last);last=t;n=0;}}float c,g;gfx_load(&c,&g);char b[48];snprintf(b,sizeof b,"%.0f fps   CPU %.1f   GPU %.1f ms",fps,c,g);gfx_ortho();rrect(6,5,text_w(F12,b)+14,18,9,alpha(HEX(0x000000),.6f));text(F12,13,6,HEX(0xffffff),b);batch_end();}
}
