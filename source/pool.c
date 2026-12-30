// Eight-ball pool on the bottom screen: against the 3DS or a friend. The arcade cabinet shows the same table.
#include "app.h"
#define X0 24.f
#define X1 296.f
#define Y0 36.f
#define Y1 172.f
#define BR 5.f
#define SLOW 125.f
#define VMAX_ 820.f
typedef struct{float x,y,vx,vy;bool in;}Ball;static Ball b[16];
static const float PX[6]={X0-1,160,X1+1,X0-1,160,X1+1},PY[6]={Y0-1,Y0-5,Y0-1,Y1+1,Y1+5,Y1+1};
static const u32 bc[8]={0xF6F1E2,0xE8B52E,0x2F5FB8,0xC9342B,0x6A3E9A,0xE0792A,0x2E8B4E,0x8A2F2F};
enum{MENU,PLACE,AIM,ROLL,THINK};
static int st,who,grp[2],mode,first,sunk[16],nsunk,spin,plan;static bool inhand,hold,brk,open_,before8,drag,slide,fresh;static float ang,pw,think,aim_to,spx,spy,sink_t[16];static char msg[64];static float msg_t;
static u32 sd=1;static float rf(void){sd^=sd<<13;sd^=sd>>17;sd^=sd<<5;return (sd&0xffffff)/16777216.f;}
static void say(const char*s){snprintf(msg,sizeof msg,"%s",s);msg_t=2.6f;}
static const char*name(int w){return mode==2?(w?"Player 2":"Player 1"):w?"3DS":"You";}
static int left(int g){int n=0;for(int i=1;i<16;i++)if(b[i].in&&i!=8&&(g==1?i<8:i>8))n++;return n;}
static bool legal(int i,int w){if(i<=0||!b[i].in)return false;if(!grp[w])return i!=8;if(!left(grp[w]))return i==8;return i!=8&&(grp[w]==1)==(i<8);}
static bool freeat(float x,float y,int but){if(x<X0+BR||x>X1-BR||y<Y0+BR||y>Y1-BR)return false;for(int i=0;i<16;i++)if(i!=but&&b[i].in){float dx=b[i].x-x,dy=b[i].y-y;if(dx*dx+dy*dy<4.1f*BR*BR)return false;}return true;}
static void put(int i,float x,float y){for(int k=0;k<60&&!freeat(x,y,i);k++){x+=(k&1?1:-1)*k*1.5f;if(x<X0+BR+1||x>X1-BR-1)x=CLAMP(x,X0+BR+1,X1-BR-1),y+=y<104?3:-3;}b[i]=(Ball){x,y,0,0,true};sink_t[i]=0;}
static void shoot(float a,float p){float v=90+p*(VMAX_-90);b[0].vx=cosf(a)*v;b[0].vy=sinf(a)*v;spx=cosf(a)*v;spy=sinf(a)*v;first=0;nsunk=0;before8=grp[who]&&!left(grp[who]);st=ROLL;pw=0;slide=false;}
void pool_start(int vs){sd=(u32)(app_t*7919)|1;mode=vs;static const u8 rack[15]={1,9,2,10,8,3,11,4,12,5,13,6,14,7,15};static const u8 O[15]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14};int o[15];for(int i=0;i<15;i++)o[i]=rack[O[i]];
	for(int k=0;k<30;k++){int i=rf()*15,j=rf()*15;if(i==4||j==4||i>9&&i!=14||j>9&&j!=14)continue;if((i==14)!=(j==14)||i==10||j==10)continue;int t=o[i];o[i]=o[j];o[j]=t;}
	if((o[10]<8)==(o[14]<8)){for(int i=0;i<10;i++)if(o[i]!=8&&(o[i]<8)!=(o[10]<8)){int t=o[i];o[i]=o[14];o[14]=t;break;}} // the back corners hold one of each kind
	int n=0;for(int r=0;r<5;r++)for(int c=0;c<=r;c++,n++)b[o[n]]=(Ball){218+r*BR*1.76f,104+(c-r*.5f)*BR*2.04f,0,0,true};b[0]=(Ball){92,104,0,0,true};memset(sink_t,0,sizeof sink_t);
	who=0;grp[0]=grp[1]=0;open_=brk=true;spin=0;ang=0;pw=0;st=AIM;fresh=true;drag=slide=hold=inhand=false;say(mode==2?"Player 1 breaks":"Your break");}
static void turn(int w,bool hand){hold=false;inhand=hand;who=w;spin=0;pw=0;drag=slide=false;fresh=true;if(hand){put(0,b[0].in?b[0].x:92,b[0].in?b[0].y:104);st=PLACE;}else st=AIM;if(w&&mode<2){st=THINK;think=0;plan=0;}}
static int winner;
static void settle(void){
	bool foul=!b[0].in||!first,mine=false;if(first&&!foul){if(!grp[who])foul=first==8&&!brk;else foul=before8?first!=8:first==8||(grp[who]==1)!=(first<8);}bool eight=!b[8].in;const char*n=name(who);char t[64];bool you=mode<2&&!who;
	if(eight){if(brk){put(8,218,104);eight=false;}else{winner=before8&&!foul?who:1-who;st=MENU;game_score=winner==0?1:0;snprintf(msg,sizeof msg,before8?(foul?"Foul on the 8 ball":"Sank the 8 ball"):"The 8 ball went in too soon");return;}}
	if(open_&&!brk&&!foul)for(int i=0;i<nsunk;i++)if(sunk[i]&&sunk[i]!=8){grp[who]=sunk[i]<8?1:2;grp[1-who]=3-grp[who];open_=false;snprintf(t,sizeof t,"%s %s %s",n,you?"have the":mode==2?"has the":"has the",grp[who]==1?"solids":"stripes");say(t);break;}
	for(int i=0;i<nsunk;i++)if(sunk[i]&&(brk||open_||(grp[who]==1)==(sunk[i]<8)))mine=true;brk=false;
	if(foul){snprintf(t,sizeof t,!b[0].in?"The white ball went in":!first?"No ball was hit":"Wrong ball first");say(t);turn(1-who,true);}
	else if(mine){inhand=hold=false;fresh=true;spin=0;st=AIM;if(who&&mode<2){st=THINK;think=0;plan=0;}}else turn(1-who,false);}
static void sink(int i){b[i].in=false;b[i].vx=b[i].vy=0;sink_t[i]=.25f;if(nsunk<16)sunk[nsunk++]=i;}
static void roll(float dt){
	float top=0;for(int i=0;i<16;i++)if(b[i].in)top=fmaxf(top,b[i].vx*b[i].vx+b[i].vy*b[i].vy);if(top<=0){settle();return;}
	int n=1+(int)(sqrtf(top)*dt/2.4f);float h=dt/n;
	for(int s=0;s<n&&st==ROLL;s++){for(int i=0;i<16;i++){Ball*p=&b[i];if(!p->in)continue;float v=sqrtf(p->vx*p->vx+p->vy*p->vy);if(v<=0)continue;float w=fmaxf(0,v-(SLOW+v*.18f)*h);p->vx*=w/v;p->vy*=w/v;p->x+=p->vx*h;p->y+=p->vy*h;
			bool gone=false;for(int k=0;k<6&&!gone;k++){float dx=p->x-PX[k],dy=p->y-PY[k],r=k%3==1?10.5f:10;if(dx*dx+dy*dy<r*r&&(k%3!=1||fabsf(p->vy)>fabsf(p->vx)*.3f))gone=true;}
			bool side=fabsf(p->x-160)<6.5f;if(side&&(p->y<Y0+1||p->y>Y1-1))gone=true;if(gone){sink(i);continue;}
			if(p->x<X0+BR){p->x=X0+BR;p->vx=fabsf(p->vx)*.78f;}if(p->x>X1-BR){p->x=X1-BR;p->vx=-fabsf(p->vx)*.78f;}if(!side||fabsf(p->vy)<=fabsf(p->vx)*.3f){if(p->y<Y0+BR){p->y=Y0+BR;p->vy=fabsf(p->vy)*.78f;}if(p->y>Y1-BR){p->y=Y1-BR;p->vy=-fabsf(p->vy)*.78f;}}}
		for(int i=0;i<16;i++)if(b[i].in)for(int j=i+1;j<16;j++)if(b[j].in){Ball*p=&b[i],*q=&b[j];float dx=q->x-p->x,dy=q->y-p->y,d=dx*dx+dy*dy;if(d>=4*BR*BR||d<1e-6f)continue;d=sqrtf(d);dx/=d;dy/=d;float o=(2*BR-d)/2;p->x-=dx*o;p->y-=dy*o;q->x+=dx*o;q->y+=dy*o;float r=(p->vx-q->vx)*dx+(p->vy-q->vy)*dy;if(r<=0)continue;r*=.98f;p->vx-=r*dx;p->vy-=r*dy;q->vx+=r*dx;q->vy+=r*dy;
				if(!i&&!first){first=j;float f=spin==1?.42f:spin==2?-.38f:.10f;f*=fminf(1,r/fmaxf(1,sqrtf(spx*spx+spy*spy))+.1f);p->vx+=spx*f*.6f;p->vy+=spy*f*.6f;}}}}
// how far the white ball gets in a direction, and which ball it meets
static float cast(float x,float y,float a,int*hit){float c=cosf(a),s=sinf(a),d=1e9;*hit=0;if(c>0)d=fminf(d,(X1-BR-x)/c);if(c<0)d=fminf(d,(X0+BR-x)/c);if(s>0)d=fminf(d,(Y1-BR-y)/s);if(s<0)d=fminf(d,(Y0+BR-y)/s);for(int i=1;i<16;i++)if(b[i].in){float dx=b[i].x-x,dy=b[i].y-y,t=dx*c+dy*s,q=dx*dx+dy*dy-t*t;if(t<=0||q>=4*BR*BR)continue;t-=sqrtf(4*BR*BR-q);if(t<d){d=t;*hit=i;}}return fmaxf(0,d);}
static bool clear_(float x0,float y0,float x1,float y1,int a,int c){float dx=x1-x0,dy=y1-y0,l=sqrtf(dx*dx+dy*dy);if(l<.1f)return true;dx/=l;dy/=l;for(int i=1;i<16;i++)if(b[i].in&&i!=a&&i!=c){float ex=b[i].x-x0,ey=b[i].y-y0,t=CLAMP(ex*dx+ey*dy,0,l);ex-=dx*t;ey-=dy*t;if(ex*ex+ey*ey<4*BR*BR-.5f)return false;}return true;}
static float best_shot(float x,float y,float*a,float*p){float top=0;for(int i=1;i<16;i++)if(legal(i,who))for(int k=0;k<6;k++){float gx=k%3==1?PX[k]:PX[k]+(k%3?-3:3),gy=PY[k]+(k<3?3:-3),dx=gx-b[i].x,dy=gy-b[i].y,d=sqrtf(dx*dx+dy*dy);if(d<1)d=1;dx/=d;dy/=d;if(k%3==1&&fabsf(dy)<.55f)continue;float hx=b[i].x-dx*2*BR,hy=b[i].y-dy*2*BR;if(hx<X0+BR-1||hx>X1-BR+1||hy<Y0+BR-1||hy>Y1-BR+1)continue;float cx=hx-x,cy=hy-y,l=sqrtf(cx*cx+cy*cy);if(l<.5f)continue;float cut=(cx*dx+cy*dy)/l;if(cut<.25f)continue;if(!clear_(x,y,hx,hy,i,0)||!clear_(b[i].x,b[i].y,gx,gy,i,0))continue;
		float q=cut*cut*400/(200+l+d*1.6f);if(q>top){top=q;*a=atan2f(cy,cx);float v=sqrtf(2*SLOW*(l+d*1.5f/(cut*cut)))*1.25f+60;*p=CLAMP((v-90)/(VMAX_-90),.12f,.85f);}}return top;}
static void ai(float dt){think+=dt;if(!plan){plan=1;float p=.4f;if(brk){aim_to=0;pw=.97f;}
		else{if(!b[0].in)put(0,92,104);if(inhand){float bx=b[0].x,by=b[0].y,bs=best_shot(bx,by,&aim_to,&p);for(int i=0;i<24;i++){float x=X0+12+rf()*(X1-X0-24),y=Y0+12+rf()*(Y1-Y0-24),a,q=0;if(!freeat(x,y,0))continue;float s=best_shot(x,y,&a,&q);if(s>bs){bs=s;bx=x;by=y;}}b[0].x=bx;b[0].y=by;}
			if(best_shot(b[0].x,b[0].y,&aim_to,&p)<=0){float near=1e9;bool ok=false;p=.45f;for(int i=1;i<16;i++)if(legal(i,who)){float dx=b[i].x-b[0].x,dy=b[i].y-b[0].y,d=dx*dx+dy*dy;bool c=clear_(b[0].x,b[0].y,b[i].x,b[i].y,i,0);if((c&&!ok)||(c==ok&&d<near)){near=d;ok=c;aim_to=atan2f(dy,dx);}}
				if(!ok)for(int i=0;i<240;i++){float a=i*2*PI_F/240,x=b[0].x,y=b[0].y;int h;float d=cast(x,y,a,&h);if(h)continue;x+=cosf(a)*d;y+=sinf(a)*d;float r=(x<X0+BR+.5f||x>X1-BR-.5f)?PI_F-a:-a;cast(x+cosf(r)*.6f,y+sinf(r)*.6f,r,&h);if(legal(h,who)){aim_to=a;p=.6f;break;}}}
			pw=p;}
		float e=mode?.007f:.035f;aim_to+=(rf()+rf()-1)*e;pw=CLAMP(pw*(1+(rf()-.5f)*(mode?.08f:.3f)),.1f,1);}
	float d=remainderf(aim_to-ang,2*PI_F);ang+=d*fminf(1,dt*5);if(think>1.3f){ang=aim_to;float p=pw;shoot(ang,p);}}
void pool_tick(Input*in,float dt){
	msg_t-=dt;for(int i=0;i<16;i++)if(sink_t[i]>0)sink_t[i]-=dt;
	if(st==ROLL){roll(dt);if(st==MENU){game_state=2;if(mode<2&&!winner){save.hi_pool++;ui_toast("You win!");}lib_save();}return;}
	if(st==THINK){ai(dt);return;}
	if(fresh){fresh=false;float bd=1e9;if(!brk)for(int i=1;i<16;i++)if(legal(i,who)){float dx=b[i].x-b[0].x,dy=b[i].y-b[0].y;if(dx*dx+dy*dy<bd){bd=dx*dx+dy*dy;ang=atan2f(dy,dx);}}}
	if(in->tdown)hold=true;if(in->tdown){if(in->ty>=184&&in->ty<208){if(in->tx<92)spin=(spin+1)%3;else slide=true;}else if(in->ty<184&&in->ty>=26){float dx=in->tx-b[0].x,dy=in->ty-b[0].y;drag=st==PLACE&&dx*dx+dy*dy<18*18;if(!drag&&st==PLACE)st=AIM;}}
	if(in->touch&&hold){if(slide)pw=CLAMP((in->tx-112)/190.f,0,1);else if(drag){float x=CLAMP(in->tx,X0+BR,X1-BR),y=CLAMP(in->ty,Y0+BR,Y1-BR);if(freeat(x,y,0)){b[0].x=x;b[0].y=y;}}else if(in->ty<184&&in->ty>=26){float dx=in->tx-b[0].x,dy=in->ty-b[0].y;if(dx*dx+dy*dy>64)ang=atan2f(dy,dx);}}
	if(in->tup){drag=false;if(slide){slide=false;if(pw>.03f){shoot(ang,pw);return;}pw=0;}}
	static float held;int k=(in->held&B_RIGHT?1:0)-(in->held&B_LEFT?1:0);if(k){held+=dt;ang+=k*dt*(held<.35f?.06f:held<1?.35f:1.3f);}else held=0;
	if(in->held&B_UP)pw=fminf(1,pw+dt*.6f);if(in->held&B_DOWN)pw=fmaxf(0,pw-dt*.6f);if(in->down&B_A){if(st==PLACE)st=AIM;shoot(ang,pw>.03f?pw:.45f);}}
// ---- drawing: q makes rectangles, on the bottom screen or on the cabinet
typedef void(*Q)(float,float,float,float,u32);
static void disc(Q q,bool flat,float x,float y,float r,u32 c){if(flat){circle(x,y,r,c);return;}q(x-r,y-r*.45f,2*r,r*.9f,c);q(x-r*.72f,y-r*.8f,r*1.44f,r*1.6f,c);}
static void one(Q q,bool flat,int i,float x,float y,float r){
	if(!flat){disc(q,0,x,y,r,HEX(i>8||!i?bc[0]:i==8?0x15151a:bc[i]));if(i>8)q(x-r,y-r*.45f,2*r,r*.9f,HEX(bc[i-8]));return;}
	disc(q,1,x,y,r,HEX(i==0||i>8?bc[0]:i==8?0x15151a:bc[i]));if(i>8){q(x-r*.86f,y-r*.45f,r*1.72f,r*.9f,HEX(bc[i-8]));}if(i==8)disc(q,1,x,y,r*.4f,HEX(bc[0]));if(i)disc(q,1,x-r*.3f,y-r*.42f,r*.24f,alpha(0xffffffff,.6f));}
void pool_scene(Q q,bool flat){
	q(0,0,320,208,HEX(0x10282b));q(X0-14,Y0-13,X1-X0+28,Y1-Y0+26,HEX(0x4a2a18));q(X0-12,Y0-11,X1-X0+24,Y1-Y0+22,HEX(0x70421F+0x000400));q(X0-5,Y0-5,X1-X0+10,Y1-Y0+10,HEX(0x155c46));q(X0,Y0,X1-X0,Y1-Y0,HEX(0x1f7a5c));
	for(int k=1;k<8;k++)if(k!=4)for(int s=0;s<2;s++)q(X0+34*k-1,s?Y1+7:Y0-9,2,2,HEX(0xf0dfae));q(X0+68,Y0,1,Y1-Y0,HEX(0x2b8a69));
	for(int k=0;k<6;k++)disc(q,flat,PX[k],PY[k],k%3==1?7.5f:9,HEX(0x08080a));
	bool aim=game_state==1&&st!=ROLL&&st!=MENU&&b[0].in;
	if(aim){int h;float c=cosf(ang),s=sinf(ang),d=cast(b[0].x,b[0].y,ang,&h);int step=flat?7:12;for(float t=BR+4;t<d;t+=step)q(b[0].x+c*t-.8f,b[0].y+s*t-.8f,1.6f,1.6f,alpha(0xffffffff,.75f));float gx=b[0].x+c*d,gy=b[0].y+s*d;if(flat){circle(gx,gy,BR,alpha(0xffffffff,.32f));}
		if(h&&!(who&&mode<2)){float nx=(b[h].x-gx)/(2*BR),ny=(b[h].y-gy)/(2*BR);u32 k=legal(h,who)?HEX(0xf0cf73):HEX(0xe2583c);for(int i=2;i<7;i++)q(b[h].x+nx*i*4.5f-.8f,b[h].y+ny*i*4.5f-.8f,1.6f,1.6f,k);}}
	for(int i=0;i<16;i++){if(b[i].in){if(flat)circle(b[i].x+1.2f,b[i].y+1.6f,BR,alpha(HEX(0x000000),.3f));one(q,flat,i,b[i].x,b[i].y,BR);}else if(sink_t[i]>0)one(q,flat,i,b[i].x,b[i].y,BR*sink_t[i]*4);}
	if(aim){float c=cosf(ang),s=sinf(ang),o=BR+4+pw*26;if(flat){line2(b[0].x-c*o,b[0].y-s*o,b[0].x-c*(o+84),b[0].y-s*(o+84),3.2f,HEX(0xd9a868));line2(b[0].x-c*o,b[0].y-s*o,b[0].x-c*(o+4),b[0].y-s*(o+4),3.2f,HEX(0x7fb8d8));line2(b[0].x-c*(o+58),b[0].y-s*(o+58),b[0].x-c*(o+84),b[0].y-s*(o+84),4,HEX(0x5a2f1a));}else for(int i=0;i<12;i++)q(b[0].x-c*(o+i*6)-1.5f,b[0].y-s*(o+i*6)-1.5f,3,3,HEX(0xd9a868));}
	if(!flat)return;
	for(int w=0;w<2;w++){bool on=who==w&&game_state==1;const char*n=name(w);float x=w?312-text_w(F12,n):8;if(on)rrect(x-5,3,text_w(F12,n)+10,17,8,HEX(0xe0a42e));text(F12,x,4,on?HEX(0x10282b):HEX(0xb9c7bb),n);float p=w?x-14:x+text_w(F12,n)+14;if(grp[w]){int m=0;for(int i=1;i<16;i++)if(i!=8&&b[i].in&&(grp[w]==1)==(i<8)){one(q,1,i,p+(w?-m:m)*9.5f,11.5f,4);m++;}if(!m)one(q,1,8,p,11.5f,4);}}
	const char*t=msg_t>0?msg:NULL;if(!t&&st==PLACE)t="Drag the white ball, or just aim";if(t&&game_state==1){float w=text_w(F12,t);rrect(160-w/2-9,96,w+18,18,9,alpha(HEX(0x10282b),.86f));text(F12,160-w/2,97,HEX(0xf3e9d2),t);}
	static const char*sn[3]={"Centre","Top","Back"};bool me=game_state==1&&(st==AIM||st==PLACE);u32 k=me?HEX(0xf3e9d2):HEX(0x5f7a78);rrect(8,188,84,18,9,HEX(0x1d3f42));circle(20,197,6,k);circle(20,spin==1?194:spin==2?200:197,2,HEX(0xc9342b));text(F12,31,189,k,sn[spin]);
	rrect(100,188,212,18,9,HEX(0x1d3f42));float w=190*pw;if(w>1)rrect(104,191,fmaxf(12,w+14),12,6,mixc(HEX(0xe0a42e),HEX(0xe2583c),pw));circle(112+w,197,7,k);if(me&&pw<.04f)text_c(F12,216,189,HEX(0xb9c7bb),"slide for power, lift to shoot");}
const char*pool_result(void){static char t[40];if(mode==2)snprintf(t,sizeof t,"%s wins",name(winner));else snprintf(t,sizeof t,winner?"The 3DS wins":"You win!");return t;}
const char*pool_why(void){return msg;}
