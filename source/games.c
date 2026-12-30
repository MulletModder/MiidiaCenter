// Small games for the bottom screen: Book Stack, Bookworm, Brick Break, Space Raid and Pool (pool.c). The arcade cabinet mirrors them.
#include "app.h"
const char*const game_names[5]={"Book Stack","Bookworm","Brick Break","Space Raid","Pool"};
int game_id,game_score,game_state; // 0 menu 1 playing 2 over
typedef struct{float x,w;u32 c;}Slab;static Slab sl[400];static int ns;static float mx,mv,mw,camy,fallx,fallw,fally,fallt,shake;static int perfect;
#define GW 20
#define GH 12
static u8 wx[GW*GH],wy[GW*GH];static int wl,dx,dy,ndx,ndy,fx,fy;static float wt;static const u32 pal[]={0x8C2F2B,0xC4892B,0x1F5A5C,0x5B3A6E,0x3F6B3A,0x27376B,0xB3552F};
static bool ask;static int vs=1; // who to play pool against
static int*best(int i){int*b[5]={&save.hi_stack,&save.hi_worm,&save.hi_brick,&save.hi_inv,&save.hi_pool};return b[i];}
static void tile(int i,float*x,float*y,float*w){*x=i<3?8+i*102:i==3?8:110;*y=i<3?30:120;*w=i==4?202:100;}
static u32 rs_=12345;static int rnd(int n){rs_^=rs_<<13;rs_^=rs_>>17;rs_^=rs_<<5;return rs_%n;}
static void food(void){if(wl>=GW*GH-1)return;for(;;){fx=rnd(GW);fy=rnd(GH);bool ok=true;for(int i=0;i<wl;i++)if(wx[i]==fx&&wy[i]==fy)ok=false;if(ok)return;}}
// ---- Brick Break
#define BC 10
#define BR 6
static u8 br_[BR*BC];static float bx,by,bvx,bvy,pdx;static int lives,level;static bool held;
static const u32 bcol[]={0xC2492F,0xE0872E,0xE0B42E,0x5C9A4C,0x3A8FA0,0x7A5AA8};
static float ptx,pvx;static void bk_serve(void){held=true;bvx=bvy=0;}
static void bk_level(void){for(int r=0;r<BR;r++)for(int c=0;c<BC;c++)br_[r*BC+c]=(level%3==1&&(r+c)%2&&r>3)||(level%3==2&&(c==4||c==5)&&r<3)?0:(r==0&&level>0)?2:1;bk_serve();}
static void bk_start(void){lives=3;level=0;pdx=ptx=160;pvx=0;bk_level();}
#define PW 52
static void over(void);
static void steer(Input*in,float dt,float lim){if(in->touch&&in->ty<208)ptx=in->tx;else ptx=pdx;float o=pdx;if(in->held&B_LEFT)pdx-=230*dt;else if(in->held&B_RIGHT)pdx+=230*dt;else if(in->touch){float d=CLAMP(ptx-pdx,-520*dt,520*dt);pdx+=d;}pdx=CLAMP(pdx,lim,320-lim);pvx=(pdx-o)/fmaxf(dt,.001f);}
static void bk_tick(Input*in,float dt){steer(in,dt,PW/2);if(held){bx=pdx;by=184;if((in->down&(B_A|B_UP))||in->tup){held=false;float s=150+level*14;bvx=s*.45f*(rnd(2)?1:-1);bvy=-s*.89f;}return;}
	float sp=fminf(150+level*14+game_score*.35f,290),l=sqrtf(bvx*bvx+bvy*bvy);if(l>1){bvx*=sp/l;bvy*=sp/l;}
	int n=1+(int)(sp*dt/3);for(int k=0;k<n;k++){float ox=bx,oy=by;bx+=bvx*dt/n;by+=bvy*dt/n;if(bx<4){bx=4;bvx=fabsf(bvx);}if(bx>316){bx=316;bvx=-fabsf(bvx);}if(by<4){by=4;bvy=fabsf(bvy);}
		if(bvy>0&&by>184&&oy<=190&&fabsf(bx-pdx)<PW/2+4){float a=CLAMP((bx-pdx)/(PW/2),-1,1)*1.05f;bvx=sinf(a)*sp;bvy=-cosf(a)*sp;by=184;}
		if(by>212){if(--lives<=0){over();return;}bk_serve();return;}
		int c=(int)((bx-5)/31),r=(int)floorf((by-28)/13);if(bx>=5&&c<BC&&r>=0&&r<BR&&br_[r*BC+c]){br_[r*BC+c]--;game_score+=br_[r*BC+c]?1:BR-r;int oc=(int)((ox-5)/31),or=(int)floorf((oy-28)/13);if(or!=r||oc==c)bvy=-bvy;else bvx=-bvx;bx=ox;by=oy;bool any=false;for(int i=0;i<BR*BC;i++)any|=br_[i]>0;if(!any){level++;game_score+=20;lives=lives<5?lives+1:5;bk_level();return;}}}
	if(fabsf(bvy)<sp*.18f)bvy=bvy<0?-sp*.2f:sp*.2f;}
// ---- Space Raid
#define IC 8
#define IR 4
static u8 iv[IR*IC];static u8 sh_[4*6];static float ix,iy,idir,istep,sx_,sy_,bmx[6],bmy[6],ufo,cool,hurt,boom,box_,boy_;static int nal,frame_;static bool shot_;
static void iv_wave(void){memset(iv,1,sizeof iv);nal=IR*IC;ix=20;iy=26+(level>5?5:level)*8;idir=1;istep=0;shot_=false;for(int i=0;i<6;i++)bmy[i]=-1;ufo=-100;}
static void iv_start(void){lives=3;level=0;pdx=ptx=160;cool=hurt=boom=0;memset(sh_,3,sizeof sh_);iv_wave();}
static void iv_tick(Input*in,float dt){cool-=dt;boom-=dt;if(hurt>0){hurt-=dt;if(hurt<=0&&lives<=0){over();}return;}
	steer(in,dt,12);if(!shot_&&cool<=0&&((in->held&(B_A|B_UP))||(in->touch&&in->ty<208))){shot_=true;sx_=pdx;sy_=182;cool=.28f;}
	int lo=99,hi=-1,bot=0;for(int i=0;i<IR*IC;i++)if(iv[i]){int c=i%IC,r=i/IC;if(c<lo)lo=c;if(c>hi)hi=c;if(r>bot)bot=r;}
	istep+=dt;float iv_t=fmaxf(.05f,.62f*(nal+3)/(IR*IC+3)-level*.03f);if(istep>=iv_t){istep=0;frame_^=1;ix+=idir*6;if(ix+hi*28+20>316||ix+lo*28<4){ix-=idir*6;idir=-idir;iy+=9;}if(iy+bot*19+13>176){lives=0;hurt=.8f;return;}
		int c=rnd(IC);for(int r=IR-1;r>=0;r--)if(iv[r*IC+c]){int m=2+(level>3?3:level);for(int k=0;k<m&&k<6;k++)if(bmy[k]<0){if(rnd(3)){bmx[k]=ix+c*28+10;bmy[k]=iy+r*19+13;}break;}break;}}
	if(ufo>-40)ufo+=dt*62;else if(rnd(900)==0)ufo=-39;if(ufo>330)ufo=-100;
	#define SHIELD(X,Y) ({int g_=-1;if((Y)>=156&&(Y)<172)for(int b_=0;b_<4;b_++){int c_=(int)floorf(((X)-(27+b_*76))/13);if(c_>=0&&c_<3){int q_=b_*6+((Y)>=164?3:0)+c_;if(sh_[q_])g_=q_;}}g_;})
	if(shot_){float o=sy_;sy_-=300*dt;(void)o;if(sy_<0)shot_=false;int g=SHIELD(sx_,sy_);if(g>=0){sh_[g]--;shot_=false;}
		if(shot_&&ufo>-30&&sy_<20&&fabsf(sx_-ufo-11)<14){box_=ufo+11;boy_=14;boom=.35f;ufo=-100;shot_=false;game_score+=50;}
		for(int i=0;i<IR*IC&&shot_;i++)if(iv[i]){float x=ix+i%IC*28,y=iy+i/IC*19;if(sx_>x-1&&sx_<x+21&&sy_>y-2&&sy_<y+14){iv[i]=0;nal--;shot_=false;game_score+=(IR-i/IC)*5;box_=x+10;boy_=y+6;boom=.25f;}}
		if(!nal){level++;if(lives<5)lives++;iv_wave();return;}}
	for(int k=0;k<6;k++)if(bmy[k]>=0){bmy[k]+=(105+level*8)*dt;int g=SHIELD(bmx[k],bmy[k]);if(g>=0){sh_[g]--;bmy[k]=-1;}else if(bmy[k]>180&&bmy[k]<194&&fabsf(bmx[k]-pdx)<12){lives--;hurt=1;for(int i=0;i<6;i++)bmy[i]=-1;shot_=false;box_=pdx;boy_=188;boom=.6f;return;}else if(bmy[k]>206)bmy[k]=-1;}}
static void start(int id){rs_^=(u32)(app_t*1000)|1;game_id=id;game_state=1;game_score=0;if(!id){ns=1;sl[0]=(Slab){100,120,HEX(0x6d4428)};mx=0;mv=95;mw=120;camy=0;fallt=0;perfect=0;}else if(id==2)bk_start();else if(id==3)iv_start();else if(id==4)pool_start(vs);else{wl=4;for(int i=0;i<wl;i++){wx[i]=8-i;wy[i]=6;}dx=ndx=1;dy=ndy=0;wt=0;food();}}
void game_start(int id){start(id);}
static void over(void){game_state=2;int*h=best(game_id);if(game_score>*h){*h=game_score;ui_toast("New high score!");}lib_save();}
void game_tick(Input*in,float dt,int gy){
	if(game_state!=1){if(in){if(game_state==0&&ask){if(in->down&B_UP)vs=(vs+2)%3;if(in->down&B_DOWN)vs=(vs+1)%3;if(in->down&B_B){ask=false;return;}int go=in->down&B_A?vs:-1;if(in->tdown){for(int i=0;i<3;i++)if(in->tx>=60&&in->tx<260&&in->ty>=62+i*42&&in->ty<98+i*42)go=i;if(go<0&&in->ty<gy)ask=false;}if(go>=0){vs=go;ask=false;start(4);}return;}
		int go=-1;if(game_state==0){int k=(in->down&B_RIGHT?1:0)-(in->down&B_LEFT?1:0);if(k)game_id=(game_id+5+k)%5;if(in->down&B_DOWN&&game_id<3)game_id=game_id?4:3;else if(in->down&B_UP&&game_id>2)game_id=game_id==3?0:1;}if(in->down&B_A)go=game_id;if(in->tdown&&in->ty<gy){if(game_state==2)game_state=0;else for(int i=0;i<5;i++){float x,y,w;tile(i,&x,&y,&w);if(in->tx>=x&&in->tx<x+w&&in->ty>=y&&in->ty<y+86)go=i;}}if(go==4&&game_state==0){game_id=4;ask=true;}else if(go>=0)start(go);if(in->down&B_B)game_state=0;}return;}
	if(!in)return; // paused while another tab is open
	if(in->down&B_B){game_state=0;return;}
	if(!game_id){mx+=mv*dt;if(mx<-mw*.2f){mx=-mw*.2f;mv=fabsf(mv);}if(mx+mw>320+mw*.2f){mx=320+mw*.2f-mw;mv=-fabsf(mv);}camy+=((ns>7?(ns-7)*16:0)-camy)*fminf(1,dt*6);shake=fmaxf(0,shake-dt*3);if(fallt>0){fallt-=dt;fally+=dt*220;}
		if((in->down&(B_A|B_DOWN|B_UP))||(in->tdown&&in->ty<gy)){Slab*t=&sl[ns-1];float a=fmaxf(mx,t->x),b=fminf(mx+mw,t->x+t->w);if(b-a<=1){fallx=mx;fallw=mw;fally=0;fallt=1;over();return;}
			if(fabsf(mx-t->x)<3.5f){a=t->x;b=t->x+t->w;perfect++;if(perfect>=3&&b-a<120){a-=3;b+=3;}}else{perfect=0;fallx=mx<a?mx:b;fallw=mw-(b-a);fally=0;fallt=1;}
			shake=1;if(ns<400)sl[ns++]=(Slab){a,b-a,HEX(pal[rnd(7)])};mw=b-a;game_score++;mv=(95+game_score*4.5f)*(rnd(2)?1:-1);if(fabsf(mv)>260)mv=mv<0?-260:260;mx=mv>0?0:320-mw;}}
	else if(game_id==2)bk_tick(in,dt);else if(game_id==3)iv_tick(in,dt);else if(game_id==4)pool_tick(in,dt);
	else{if(in->down&B_LEFT&&!dx){ndx=-1;ndy=0;}if(in->down&B_RIGHT&&!dx){ndx=1;ndy=0;}if(in->down&B_UP&&!dy){ndy=-1;ndx=0;}if(in->down&B_DOWN&&!dy){ndy=1;ndx=0;}
		if(in->tdown&&in->ty<gy){float hx=wx[0]*16+8,hy=wy[0]*16+16;if(dx){ndy=in->ty>hy?1:-1;ndx=0;}else{ndx=in->tx>hx?1:-1;ndy=0;}}
		wt+=dt;float sp=fmaxf(.075f,.17f-game_score*.0022f);if(wt>=sp){wt-=sp;dx=ndx;dy=ndy;int x=(wx[0]+dx+GW)%GW,y=(wy[0]+dy+GH)%GH;bool eat=x==fx&&y==fy;for(int i=0;i<wl-(eat?0:1);i++)if(wx[i]==x&&wy[i]==y){over();return;}if(eat&&wl<GW*GH)wl++;memmove(wx+1,wx,wl-1);memmove(wy+1,wy,wl-1);wx[0]=x;wy[0]=y;if(eat){game_score++;food();}}}
}
typedef void(*Q)(float,float,float,float,u32);static Q q;static void q3(float,float,float,float,u32);
static void bug(float x,float y,int kind,int f,u32 c){ // 10x7 cells of 2 px, as runs
	static const u16 S[2][2][7]={{{0x030,0x078,0x1fe,0x333,0x3ff,0x084,0x14a},{0x030,0x078,0x1fe,0x333,0x3ff,0x14a,0x201}},{{0x102,0x084,0x1fe,0x3b7,0x3ff,0x2fd,0x084},{0x102,0x285,0x3ff,0x3b7,0x1fe,0x084,0x102}}};
	if(q==q3){q(x+2,y+3,16,8,c);q(x+5,y+5,3,3,HEX(0x0b1020));q(x+12,y+5,3,3,HEX(0x0b1020));return;}
	for(int r=0;r<7;r++){int m=S[kind&1][f&1][r];for(int i=0;i<10;){if(!(m>>i&1)){i++;continue;}int j=i;while(j<10&&(m>>j&1))j++;q(x+i*2,y+r*2,(j-i)*2,2,c);i=j;}}}
static const u32 ivc[4]={0xE58AC0,0x8FD3E8,0x8FE0A0,0xF0D070};
static void scene(void){
	if(!game_id){q(0,0,320,208,HEX(0x1b2744));for(int i=0;i<6;i++)q(20+i*54,30+(i*37)%60+camy*.1f,2,2,HEX(0x8fa0d0));q(0,186+camy,320,60,HEX(0x5a3420));for(int i=0;i<ns;i++){float y=170-i*16+camy;if(y>208||y<-16)continue;q(sl[i].x,y,sl[i].w,15,sl[i].c);q(sl[i].x,y+2,sl[i].w,1.5f,mixc(sl[i].c,0xffffffff,.3f));q(sl[i].x+fminf(8,sl[i].w*.2f),y,3,15,HEX(0xe8c069));}
		if(game_state==1){q(mx,170-ns*16+camy-4,mw,15,HEX(pal[ns%7]));q(mx+fminf(8,mw*.2f),170-ns*16+camy-4,3,15,HEX(0xe8c069));}if(fallt>0)q(fallx,170-(ns-1)*16+camy+fally,fallw,15,alpha(HEX(0xc2492f),fallt));}
	else if(game_id==4)pool_scene(q,q!=q3);
	else if(game_id==2){q(0,0,320,208,HEX(0x131a33));for(int r=0;r<BR;r++)for(int c=0;c<BC;c++)if(br_[r*BC+c]){u32 k=HEX(bcol[r]);if(br_[r*BC+c]>1)k=HEX(0xaab4c4);q(6+c*31,29+r*13,29,11,k);q(6+c*31,29+r*13,29,2,mixc(k,0xffffffff,.35f));}q(pdx-PW/2,188,PW,7,HEX(0xf3e9d2));q(pdx-PW/2,188,6,7,HEX(0xe0a42e));q(pdx+PW/2-6,188,6,7,HEX(0xe0a42e));if(game_state==1)q(bx-3.5f,by-3.5f,7,7,0xffffffff);for(int i=0;i<lives;i++)q(308-i*12,8,8,4,HEX(0xe0a42e));}
	else if(game_id==3){q(0,0,320,208,HEX(0x0b1020));for(int i=0;i<18;i++)q((i*73)%320,(i*47+(int)(app_t*6)*1)%200,1.5f,1.5f,HEX(0x5a6690));for(int i=0;i<IR*IC;i++)if(iv[i])bug(ix+i%IC*28,iy+i/IC*19,i/IC,frame_,HEX(ivc[i/IC]));
		for(int b=0;b<4;b++)for(int j=0;j<6;j++)if(sh_[b*6+j])q(27+b*76+j%3*13,156+j/3*8,13,8,mixc(HEX(0x2a4a3a),HEX(0x5fd38a),sh_[b*6+j]/3.f));
		if(hurt<=0||((int)(app_t*12)&1)){q(pdx-11,189,22,7,HEX(0x8fe0a0));q(pdx-7,185,14,4,HEX(0x8fe0a0));q(pdx-1.5f,180,3,5,HEX(0x8fe0a0));}if(shot_)q(sx_-1,sy_-7,2.5f,8,0xffffffff);for(int k=0;k<6;k++)if(bmy[k]>=0)q(bmx[k]-1+((int)(bmy[k]/6)&1)*2,bmy[k]-6,2.5f,8,HEX(0xf08060));
		if(ufo>-40){q(ufo+5,9,12,4,HEX(0xe0503c));q(ufo,13,22,5,HEX(0xe0503c));}if(boom>0){float k=boom*20;u32 c=HEX(0xffd070);q(box_-9+k*.3f,boy_-1,18-k*.6f,3,c);q(box_-1,boy_-8,3,16,c);q(box_-6,boy_-6,4,4,c);q(box_+4,boy_+3,4,4,c);q(box_+4,boy_-6,4,4,c);q(box_-6,boy_+3,4,4,c);}for(int i=0;i<lives;i++)q(308-i*12,8,8,5,HEX(0x8fe0a0));}
	else{q(0,0,320,208,HEX(0xefe4c8));for(int i=1;i<13;i++)q(0,7+i*16,320,1,HEX(0xd9caa6));q(fx*16+2,fy*16+9,12,13,HEX(0xc2492f));q(fx*16+4,fy*16+9,1.5f,13,HEX(0xe8c069));for(int i=wl-1;i>=0;i--){u32 c=(i&1)?HEX(0x3f7d43):HEX(0x5c9a4c);q(wx[i]*16+1,wy[i]*16+9,14,14,i?c:HEX(0x2f6a35));}q(wx[0]*16+(dx<0?3:9),wy[0]*16+12,3,3,0xffffffff);q(wx[0]*16+(dx<0?3:9)+(dx?0:-6),wy[0]*16+(dx?17:12),3,3,0xffffffff);}
}
void game_draw(void){
	if(game_state==0){text(F16,10,6,HEX(0xf3e9d2),"Pick a game");for(int i=0;i<5;i++){float x,y,w;tile(i,&x,&y,&w);bool on=i==game_id;rrect(x,y,w,86,8,on?HEX(0xe0a42e):HEX(0x1d3f42));static const u32 bg[5]={0x1b2744,0xefe4c8,0x131a33,0x0b1020,0x1f7a5c};rrect(x+3,y+3,w-6,48,6,HEX(bg[i]));float cx=x+w/2;
			if(!i)for(int k=0;k<3;k++)rrect(cx-30+k*4,y+35-k*13,60-k*6,11,2,HEX(pal[k]));else if(i==1)for(int k=0;k<6;k++)circle(cx-35+k*14,y+26+sinf(app_t*4+k)*6,8,k==5?HEX(0x2f6a35):HEX(0x5c9a4c));
			else if(i==2){for(int r=0;r<2;r++)for(int c=0;c<5;c++)rect(cx-43+c*17.5f,y+8+r*9,16,7,HEX(bcol[r*2+(c&1)]));rect(cx-16+sinf(app_t*2)*24,y+42,32,4,HEX(0xf3e9d2));circle(cx+sinf(app_t*2)*24,y+34-fabsf(sinf(app_t*4))*6,3,0xffffffff);}else if(i==4){circle(cx-60,y+27,8,HEX(0xf6f1e2));static const u32 pc[3]={0xe8b52e,0x15151a,0xc9342b};for(int k=0;k<3;k++)for(int j=0;j<=k;j++)circle(cx+24+k*14,y+27+(j-k*.5f)*16,7.5f,HEX(pc[(k+j)%3]));for(int k=0;k<7;k++)rect(cx-46+k*8,y+26,3,1.5f,alpha(0xffffffff,.7f));}else{q=rect;for(int k=0;k<3;k++)bug(cx-40+k*30,y+10,k,(int)(app_t*2),HEX(ivc[k]));rect(cx-9,y+42,18,5,HEX(0x8fe0a0));rect(cx-1.5f,y+38,3,5,HEX(0x8fe0a0));}
			u32 c=on?HEX(0x10282b):HEX(0xf3e9d2);text(F12,x+8,y+53,c,game_names[i]);char b[32];snprintf(b,sizeof b,i==4?"Won %d":"Best %d",*best(i));text(F12,x+8,y+68,on?c:HEX(0xb9c7bb),b);if(i==4){const char*t="8 ball, for one or two";text(F12,x+w-8-text_w(F12,t),y+68,on?c:HEX(0xb9c7bb),t);}}
		if(ask){rect(0,0,320,208,alpha(HEX(0x08181a),.8f));rrect(48,22,224,172,12,HEX(0x10282b));text_c(F16,160,32,HEX(0xf3e9d2),"Play pool against");static const char*o[3]={"The 3DS, easy","The 3DS, good","A friend, taking turns"};for(int i=0;i<3;i++){rrect(60,62+i*42,200,36,9,i==vs?HEX(0xe0a42e):HEX(0x1d3f42));text_c(F16,160,70+i*42,i==vs?HEX(0x10282b):HEX(0xf3e9d2),o[i]);}}return;}
	q=rect;clip_y(0,208);scene();clip_y(0,0);char b[32];snprintf(b,sizeof b,"%d",game_score);if(game_id==4){}else if(game_id<2)text(F28,12,4,game_id?HEX(0x3a2c22):HEX(0xf3e9d2),b);else text(F16,8,3,HEX(0xf3e9d2),b);if(game_id==2&&held&&game_state==1)text_c(F12,160,130,HEX(0xf3e9d2),"Slide to move. Lift the stylus or press A to launch.");
	if(game_state==2){rrect(50,62,220,92,10,HEX(0x10282b));bool po=game_id==4;text_c(F28,160,66,HEX(0xe0a42e),po?pool_result():"Game over");snprintf(b,sizeof b,"Score %d   Best %d",game_score,*best(game_id));text_c(po?F12:F16,160,po?105:102,HEX(0xf3e9d2),po?pool_why():b);text_c(F12,160,130,HEX(0xb9c7bb),"A to play again, B for the menu");}
}
static const float*so,*sr,*sd;static float sz;static void q3(float x,float y,float w,float h,u32 c){float x1=CLAMP(x+w,0,320),y1=CLAMP(y+h,0,208);x=CLAMP(x,0,320);y=CLAMP(y,0,208);if(x1<=x||y1<=y)return;float p[4][3],X[4]={x,x1,x1,x},Y[4]={y,y,y1,y1};float n[3]={sr[2]*sd[1]*-1,0,0};n[0]=sd[1]*sr[2]-sd[2]*sr[1];n[1]=sd[2]*sr[0]-sd[0]*sr[2];n[2]=sd[0]*sr[1]-sd[1]*sr[0];float l=sqrtf(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);for(int i=0;i<4;i++)for(int k=0;k<3;k++)p[i][k]=so[k]+sr[k]*X[i]+sd[k]*Y[i]+n[k]/l*sz;quad3(NULL,G_DEPTH,p[0],p[1],p[2],p[3],0,0,0,0,c);sz+=.00006f;}
void game_snap3(const float o[3],const float r[3],const float d[3]){so=o;sr=r;sd=d;sz=.0015f;q=q3;if(!game_state){q3(0,0,320,208,HEX(0x1b2744));for(int k=0;k<10;k++)q3(60+k*20,95+sinf(app_t*3+k*.7f)*28,18,18,k==9?HEX(0xe0a42e):HEX(0x5c9a4c));if(fmodf(app_t,1)<.6f){float p[3];for(int i=0;i<3;i++)p[i]=o[i]+r[i]*70+d[i]*150-0*sz;float s=1.0f;float R2[3],D2[3];for(int i=0;i<3;i++){R2[i]=r[i]*s;D2[i]=d[i]*s*1.35f;}
			float n[3]={d[1]*r[2]-d[2]*r[1],d[2]*r[0]-d[0]*r[2],d[0]*r[1]-d[1]*r[0]},l=sqrtf(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);for(int i=0;i<3;i++)p[i]+=n[i]/l*.006f;text3(F28,p,R2,D2,0,HEX(0xf3e9d2),"PRESS START",G_DEPTH|G_NOWRITE);}}else scene();}
