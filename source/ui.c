// Bottom screen: tabs, lists, reader, players, counters
#include "app.h"
int tab;bool ui_comics;float app_t;bool want_quit;
#define BG HEX(0x10282b)
#define PANEL HEX(0x1d3f42)
#define CREAM HEX(0xf3e9d2)
#define MUTE HEX(0xb9c7bb)
#define GOLD HEX(0xe0a42e)
#define RED HEX(0xc2492f)
#define TY 208
static float scr[K_N],vel;static bool moved;static int px,py,sx,sy;static float hold;static char toast[96];static float toast_t;static bool overlay,add_open,help_open,set_open;
static u32 B;static Input I;
void ui_toast(const char*s){snprintf(toast,sizeof toast,"%s",s);toast_t=3;}
static bool hit(float x,float y,float w,float h){return I.tup&&!moved&&sx>=x&&sx<x+w&&sy>=y&&sy<y+h&&I.tx>=x-8&&I.tx<x+w+8&&I.ty>=y-8&&I.ty<y+h+8;}
static bool press(float x,float y,float w,float h){return I.touch&&!moved&&sx>=x&&sx<x+w&&sy>=y&&sy<y+h;}
void ui_tab(int t){if(t==tab)return;if(rd.panel>=0)panel_off();tab=t;overlay=false;vel=0;bool busy=pl.open&&pl.video&&!pl.ended;if(!busy){static const int S[]={0,0,1,2,3,3};if(t==TAB_READ){room_go(0);vw.tzoom=0;}else if(t==TAB_MUSIC&&vw.st==2){}else{room_go(S[t]);vw.tzoom=0;}vw.full=false;}}
static void mmss(char*b,double t){int s=(int)t;if(s>=3600)sprintf(b,"%d:%02d:%02d",s/3600,s/60%60,s%60);else sprintf(b,"%d:%02d",s/60,s%60);}
static Item*sheet;static int chv=-1,pick=-1;static bool chedit,arm; // channel sheet, open channel, picker
static void show(void){bool v=pl.video;room_go(v?1:2);vw.tzoom=v?1:0;}
static void open_item(int k,int i){Item*it=lib_get(k,i);if(!it)return;sel[k]=i;if(it->readable==2){ui_toast("That file can't be opened.");return;}
	if(k<=K_COMIC){if(rd.it!=it&&!reader_open(it)){ui_toast(rd.err);return;}if(!rd.is_text){static bool told;if(!told)ui_toast("Tap a panel to zoom in");told=true;}ui_tab(TAB_READ);if(!(pl.open&&pl.video&&!pl.ended))room_go(0);}
	else{ch_on=-1;if(!player_open(it)){ui_toast(pl.err);return;}show();}}
static void btn(float x,float y,float w,float h,const char*s,int ic,bool on){bool p=press(x,y,w,h);u32 bg=on?GOLD:p?HEX(0x2d5a5d):PANEL,fg=on?BG:CREAM;rrect(x,y,w,h,7,bg);float tw=s?text_w(F12,s):0,iw=ic>=0?16:0,gap=s&&ic>=0?5:0,X=x+(w-tw-iw-gap)/2;if(ic>=0)icon(ic,X,y+(h-16)/2,16,fg);if(s)text(F12,floorf(X+iw+gap),y+floorf((h-text_h(F12))/2),fg,s);}
// ---- lists
#define ROW 27
// scrolling, the Control Pad and taps for a list of n rows; returns the row that was tapped, or -1
static int nav(int n,int*se,float*sc,float y0,float y1,float dt){
	float H=y1-y0,mx=fmaxf(0,n*ROW-H);int o=*se;if(n){if(B&B_UP)*se=(*se+n-1)%n;if(B&B_DOWN)*se=(*se+1)%n;}
	static float rep;if(I.held&(B_UP|B_DOWN)){rep+=dt;if(rep>.4f&&n){rep-=.07f;*se=CLAMP(*se+(I.held&B_DOWN?1:-1),0,n-1);}}else rep=0;
	if(*se!=o){float y=*se*ROW;if(y<*sc)*sc=y;if(y+ROW>*sc+H)*sc=y+ROW-H;}
	if(I.touch&&!I.tdown&&sy>=y0&&sy<y1&&moved){*sc-=I.ty-py;vel=-(I.ty-py)/fmaxf(dt,.01f);}else if(!I.touch){*sc+=vel*dt;vel*=powf(.02f,dt);}
	*sc=CLAMP(*sc,0,mx);
	if(hit(0,y0,320,H)&&I.ty<y1&&sy>=y0){int i=(int)((I.ty-y0+*sc)/ROW);if(i<n)return i;}
	return -1;}
static void bar(int n,float sc,float y0,float y1){float H=y1-y0;if(n*ROW>H){float h=fmaxf(16,H*H/(n*ROW)),y=y0+(H-h)*sc/(n*ROW-H);rrect(316,y,3,h,1.5f,MUTE);}}
#define ROWS(n,sc,y0,y1) clip_y(y0,y1);for(int i=(int)((sc)/ROW);i<(n)&&i*ROW-(sc)<(y1)-(y0);i++)
static int kind_icon(int k){return k==K_MUSIC?IC_DISC:k==K_MOVIE?IC_FILM:IC_TV;}
static void list_tick(int k,float y0,float y1,float dt){int i=nav(kcount[k],&sel[k],&scr[k],y0,y1,dt);if(i>=0){if(k<=K_COMIC&&sel[k]!=i)sel[k]=i;else if(k>K_COMIC&&I.tx>=284){sel[k]=i;sheet=lib_get(k,i);}else open_item(k,i);}if(B&B_A)open_item(k,sel[k]);}
static void list_draw(int k,float y0,float y1){
	int n=kcount[k];if(!n){static const char*m[]={"No books yet","No comics yet","No videos yet","No music yet","No movies yet"},*e[]={"TXT, EPUB, DOCX, PDF, HTML, MD, RTF, ODT","CBZ, ZIP, PDF, or a folder of pictures","MP4 files, 400x240 plays best","MP3, M4A, OGG, FLAC, WAV","MP4 files in the movies folder"};text_c(F16,160,y0+16,CREAM,m[k]);text_c(F12,160,y0+38,MUTE,e[k]);if(y1-y0>90){text_c(F12,160,y0+55,MUTE,"Shelf > Add shows how to put files here.");if(!save.examples)text_c(F12,160,y0+72,MUTE,"Built-in media is hidden (Settings).");}return;}
	ROWS(n,scr[k],y0,y1){Item*it=lib_get(k,i);float y=y0+i*ROW-scr[k];if(i==sel[k])rrect(6,y+1,308,ROW-2,6,PANEL);bool on=pl.it==it||rd.it==it;
		bool bad=it->readable==2;if(k<=K_COMIC){if(bad);else if(it->cover)image(it->cover,11,y+3,14,ROW-6,0,0,it->cu,it->cv,0xffffffff);else{rrect(12,y+4,13,ROW-8,2,it->color);rect(14,y+7,9,1.5f,GOLD);}}else icon(on&&!pl.paused?IC_PLAYING:kind_icon(k),11,y+6,15,on?GOLD:MUTE);
		float R=306;if(k>K_COMIC){icon(IC_PLUS,292,y+6,15,MUTE);R=284;}
		char b[32]="";if(bad)snprintf(b,sizeof b,"can't open");else if(k<=K_COMIC){if(it->done)icon(IC_TICK,290,y+6,15,HEX(0x7fc98a));if(!it->done&&it->pos&&it->total){int q=it->pos*100LL/it->total;snprintf(b,sizeof b,"%d%%",CLAMP(q,1,99));}else if(!it->done&&!it->pos)snprintf(b,sizeof b,"new");}else if(it->total>0)mmss(b,it->total);
		float w=b[0]?text_w(F12,b):0;if(b[0])text(F12,R-w,y+7,MUTE,b);text_fit(F12,32,y+7,(it->done&&k<=K_COMIC?284:R-8-w)-36,bad?HEX(0x7c918a):on?GOLD:CREAM,it->title);}
	clip_y(0,0);bar(n,scr[k],y0,y1);}
// ---- channels
static int chsel,rsel;static float chscr,rscr;
static int make_channel(void){char b[40];snprintf(b,sizeof b,"Channel %d",nchans+1);if(nchans>=CH_MAX){ui_toast("There is room for 32 channels.");return -1;}if(!plat_text(b,sizeof b,"Name the channel"))return -1;return ch_new(b);}
static void play_row(int r){if(!ch_play(chv,r)){ui_toast(pl.err[0]?pl.err:"That can't be played.");return;}show();}
static void play_ch(void){if(ch_play(chv,chans[chv].cur)){show();return;}ch_on=chv;if(ch_step(1))show();else ui_toast("Nothing in this channel can be played.");}
static void open_ch(int c){chv=c;chedit=arm=false;rsel=chans[c].cur;rscr=0;}
static void ch_list_tick(float y0,float y1,float dt){int i=nav(nchans+1,&chsel,&chscr,y0,y1,dt);if(B&B_A)i=chsel;if(i<0)return;chsel=i;if(i==nchans){int c=make_channel();if(c>=0){open_ch(c);pick=0;}return;}
	if(I.tup&&I.tx>=276){open_ch(i);if(chans[i].nv)play_ch();else ui_toast("This channel is empty. Tap Add.");}else open_ch(i);}
static void ch_list_draw(float y0,float y1){int n=nchans+1;ROWS(n,chscr,y0,y1){float y=y0+i*ROW-chscr;if(i==chsel)rrect(6,y+1,308,ROW-2,6,PANEL);if(i==nchans){icon(IC_PLUS,11,y+6,15,GOLD);text(F12,32,y+7,GOLD,"New channel");if(!nchans)text_fit(F12,116,y+7,196,MUTE,"a playlist of films and songs");continue;}
		Channel*c=&chans[i];bool on=i==ch_on&&pl.open;icon(IC_CHANNEL,11,y+6,15,on?GOLD:MUTE);char b[32];snprintf(b,sizeof b,"%d item%s",c->nv,c->nv==1?"":"s");float w=text_w(F12,b);text(F12,278-w,y+7,MUTE,b);text_fit(F12,32,y+7,238-w,on?GOLD:CREAM,c->name);icon(IC_PLAYING,292,y+6,15,GOLD);}
	clip_y(0,0);bar(n,chscr,y0,y1);}
static void shuffle_on(bool ch,int k){ // ch: the open channel, else the list of kind k
	save.shuffle^=1;if(!save.shuffle){ui_toast("Shuffle is off.");return;}if(pl.open&&!pl.ended&&(ch?ch_on==chv:ch_on<0&&pl.it->kind==k)){ui_toast("Shuffle is on.");return;}
	int n=ch?chans[chv].nv:kcount[k];if(!n){ui_toast("Shuffle is on.");return;}int r=(int)(plat_time()*1000)%n;if(ch){if(!ch_play(chv,r)){ch_on=chv;chans[chv].cur=r;if(!ch_step(1)){ui_toast("Nothing in this channel can be played.");return;}}}
	else{ch_on=-1;int t=0;for(;t<n;t++,r=(r+1)%n)if(player_open(lib_get(k,r)))break;if(t==n){ui_toast("Nothing here can be played.");return;}sel[k]=r;}show();ui_toast("Shuffle is on.");}
static void ch_view_tick(float y,float y1,float dt){Channel*c=&chans[chv];
	if(hit(6,y,34,24)||(!pl.open&&(B&B_B))){if(chedit)chedit=arm=false;else{chsel=chv;chv=-1;}return;}
	if(chedit){if(hit(44,y,86,24)){char b[40];snprintf(b,sizeof b,"%s",c->name);if(plat_text(b,sizeof b,"Name the channel"))ch_rename(chv,b);return;}if(hit(134,y,96,24)){if(arm){ch_delete(chv);chv=-1;chedit=arm=false;ui_toast("Channel deleted. The files are still there.");}else arm=true;return;}if(hit(234,y,80,24)){chedit=arm=false;return;}}
	else{if(hit(132,y,34,24)){shuffle_on(true,0);return;}if(hit(170,y,46,24)){pick=0;return;}if(hit(220,y,46,24)){chedit=true;return;}if(hit(270,y,44,24)){if(c->nv)play_ch();else ui_toast("This channel is empty. Tap Add.");return;}}
	int i=nav(c->nv,&rsel,&rscr,y+29,y1,dt);if(i>=0){rsel=i;if(!chedit)play_row(i);else if(I.tx>=282){ch_remove(chv,i);rsel=CLAMP(rsel,0,c->nv?c->nv-1:0);}else if(I.tx>=246){ch_up(chv,i);if(rsel)rsel--;}}else if(B&B_A&&c->nv&&!chedit)play_row(rsel);}
static void ch_view_draw(float y0,float y1){Channel*c=&chans[chv];btn(6,y0,34,24,NULL,IC_BACK,false);
	if(chedit){btn(44,y0,86,24,"Rename",IC_PEN,false);btn(134,y0,96,24,arm?"Really?":"Delete",IC_TRASH,arm);btn(234,y0,80,24,"Done",-1,true);}else{text_fit(F16,46,y0+2,82,CREAM,c->name);btn(132,y0,34,24,NULL,IC_SHUFFLE,save.shuffle);btn(170,y0,46,24,"Add",-1,false);btn(220,y0,46,24,"Edit",-1,false);btn(270,y0,44,24,NULL,IC_PLAYING,true);}
	y0+=29;if(!c->nv){text_c(F12,160,y0+18,CREAM,c->n?"Its files are hidden or missing.":"Nothing in this channel yet.");text_c(F12,160,y0+36,MUTE,"Tap Add to choose videos, movies and songs.");return;}
	ROWS(c->nv,rscr,y0,y1){Item*it=ch_item(chv,i);float y=y0+i*ROW-rscr;if(!it)continue;bool on=pl.it==it&&ch_on==chv;if(i==rsel)rrect(6,y+1,308,ROW-2,6,PANEL);icon(on&&!pl.paused?IC_PLAYING:kind_icon(it->kind),11,y+6,15,on?GOLD:MUTE);float R=306;if(chedit){if(i)icon(IC_UP,258,y+6,15,CREAM);icon(IC_MINUS,292,y+6,15,RED);R=252;}else if(it->total>0){char b[16];mmss(b,it->total);R-=text_w(F12,b);text(F12,R,y+7,MUTE,b);}text_fit(F12,32,y+7,R-40,on?GOLD:CREAM,it->title);}
	clip_y(0,0);bar(c->nv,rscr,y0,y1);}
// choosing what goes into a channel
static const u8 PK[3]={K_VIDEO,K_MOVIE,K_MUSIC};static void segs(float y,const char*const*n,const int*cnt,int k,int on,float all){float w=(all-(k-1)*4)/k;for(int i=0;i<k;i++){char b[40];snprintf(b,sizeof b,"%s  %d",n[i],cnt[i]);btn(6+i*(w+4),y,w,24,b,-1,i==on);}}
static int seg_hit(float y,int k,float all){float w=(all-(k-1)*4)/k;for(int i=0;i<k;i++)if(hit(6+i*(w+4),y,w,24))return i;return -1;}
static void pick_tick(float dt){if(hit(252,4,62,24)||(B&B_B)){pick=-1;return;}int s=seg_hit(33,3,308);if(s>=0)pick=s;if(B&B_RIGHT)pick=(pick+1)%3;if(B&B_LEFT)pick=(pick+2)%3;int k=PK[pick],i=nav(kcount[k],&sel[k],&scr[k],62,206,dt);if(B&B_A)i=sel[k];if(i>=0&&i<kcount[k]){sel[k]=i;if(!ch_toggle(chv,lib_get(k,i)))ui_toast("This channel is full.");}}
static void pick_draw(void){rect(0,0,320,TY,BG);char t[80];snprintf(t,sizeof t,"Add to %s",chans[chv].name);text_fit(F16,12,7,232,CREAM,t);btn(252,4,62,24,"Done",-1,true);static const char*n[]={"Videos","Movies","Songs"};int c[]={kcount[K_VIDEO],kcount[K_MOVIE],kcount[K_MUSIC]};segs(33,n,c,3,pick,308);int k=PK[pick];if(!kcount[k]){list_draw(k,62,206);return;}
	ROWS(kcount[k],scr[k],62,206){Item*it=lib_get(k,i);float y=62+i*ROW-scr[k];bool on=ch_has(chv,it);if(i==sel[k])rrect(6,y+1,308,ROW-2,6,PANEL);rrect(12,y+6,15,15,4,on?GOLD:HEX(0x2d5a5d));if(on)icon(IC_TICK,13,y+7,13,BG);text_fit(F12,36,y+7,270,on?GOLD:CREAM,it->title);}clip_y(0,0);bar(kcount[k],scr[k],62,206);}
static int shsel;static float shscr;
static void sheet_tick(float dt){if(hit(252,4,62,24)||(B&B_B)){sheet=NULL;return;}int i=nav(nchans+1,&shsel,&shscr,54,206,dt);if(B&B_A)i=shsel;if(i<0)return;shsel=i;if(i==nchans){int c=make_channel();if(c>=0)ch_toggle(c,sheet);}else if(!ch_toggle(i,sheet))ui_toast("This channel is full.");}
static void sheet_draw(void){rect(0,0,320,TY,BG);text(F16,12,7,CREAM,"Add to a channel");btn(252,4,62,24,"Done",-1,true);text_fit(F12,12,33,296,GOLD,sheet->title);ROWS(nchans+1,shscr,54,206){float y=54+i*ROW-shscr;if(i==shsel)rrect(6,y+1,308,ROW-2,6,PANEL);if(i==nchans){icon(IC_PLUS,12,y+6,15,GOLD);text(F12,36,y+7,GOLD,"New channel");continue;}bool on=ch_has(i,sheet);rrect(12,y+6,15,15,4,on?GOLD:HEX(0x2d5a5d));if(on)icon(IC_TICK,13,y+7,13,BG);text_fit(F12,36,y+7,270,on?GOLD:CREAM,chans[i].name);}clip_y(0,0);bar(nchans+1,shscr,54,206);}
// ---- shelf
static void shelf_tick(float dt){if(hit(6,4,92,24))ui_comics=false;if(hit(102,4,96,24))ui_comics=true;if(B&(B_LEFT|B_RIGHT))ui_comics^=1;if(hit(252,4,62,24)){add_open=true;return;}if(hit(212,4,34,24)){set_open=true;return;}list_tick(ui_comics?K_COMIC:K_BOOK,33,206,dt);}
static void shelf_draw(void){char b[32];snprintf(b,32,"Books  %d",kcount[K_BOOK]-kbad[K_BOOK]);btn(6,4,92,24,b,-1,!ui_comics);snprintf(b,32,"Comics  %d",kcount[K_COMIC]-kbad[K_COMIC]);btn(102,4,96,24,b,-1,ui_comics);btn(212,4,34,24,NULL,IC_GEAR,false);btn(252,4,62,24,"Add",IC_PLUS,false);list_draw(ui_comics?K_COMIC:K_BOOK,33,206);}
// ---- read
static void read_tick(float dt){
	if(!rd.it){if(hit(80,120,160,32)||(B&B_A))ui_tab(TAB_SHELF);return;}
	if(rd.panel>=0&&!overlay){if(B&(B_B|B_A)){panel_off();return;}if(B&(B_RIGHT|B_ZR))panel_step(1);if(B&(B_LEFT|B_ZL))panel_step(-1);
		if(((B&B_UP)&&!rd.pclose)||((B&B_DOWN)&&rd.pclose)||hit(252,2,33,30)){rd.pclose^=1;rd.pcx=.5f;rd.pcy=.3f;return;}if(hit(286,2,32,30)){panel_off();overlay=true;return;}
		if(rd.pclose){if(I.touch&&!I.tdown&&sy<TY){rd.pcx-=(I.tx-px)/320.f;rd.pcy-=(I.ty-py)/(float)TY;}if(I.tup&&!moved&&sy<TY)rd.pclose=false;return;}
		if(I.tup&&sy<TY){int d=I.tx-sx;if(d<-30)panel_step(1);else if(d>30)panel_step(-1);else if(!moved){if(sx<107)panel_step(-1);else if(sx>213)panel_step(1);else panel_off();}}return;}
	if(B&B_B){reader_close();ui_tab(TAB_SHELF);return;}
	if(overlay){if(B&B_A||(I.tdown&&I.ty<120&&I.ty>40)){overlay=false;moved=true;return;}
		if(I.touch&&sy>=150&&sy<176&&rd.npages>1){int p=(int)roundf(CLAMP((I.tx-24)/272.f,0,1)*(rd.npages-1));if(p!=rd.cur){reader_go(p);rd.flip=0;}}
		if(hit(12,8,90,28)){reader_close();overlay=false;ui_tab(TAB_SHELF);return;}
		if(rd.is_text){if(hit(220,8,40,28)&&save.fsize>0){save.fsize--;reader_relayout();}if(hit(266,8,40,28)&&save.fsize<2){save.fsize++;reader_relayout();}}
		else if(hit(220,8,86,28)){rd.zoom=rd.zoom>1.5f?1:2;rd.sx=rd.sy=0;}
		if(hit(108,8,106,28)&&rd.it){rd.it->done^=1;lib_save();}
		return;}
	if(rd.is_text){if(B&(B_RIGHT|B_DOWN|B_ZR))reader_go(rd.cur+1);if(B&(B_LEFT|B_UP|B_ZL))reader_go(rd.cur-1);if(B&B_A)overlay=true;
		if(I.tup&&sy<TY){int d=I.tx-sx;if(d<-30)reader_go(rd.cur+1);else if(d>30)reader_go(rd.cur-1);else if(!moved){if(sx<96)reader_go(rd.cur-1);else if(sx>224)reader_go(rd.cur+1);else overlay=true;}}return;}
	PageTex*t=reader_tex(rd.cur);float s=t?320.f*rd.zoom/t->w:1,mxx=t?fmaxf(0,t->w*s-320):0,mxy=t?fmaxf(0,t->h*s-TY):0;
	if(I.touch&&!I.tdown&&sy<TY){rd.sx-=I.tx-px;rd.sy-=I.ty-py;}
	float v=260*dt;if(I.held&B_DOWN)rd.sy+=v;if(I.held&B_UP)rd.sy-=v;static float over;if(I.touch&&mxx<=0&&abs(I.tx-sx)>abs(I.ty-sy))over=I.tx-sx;
	if(B&B_RIGHT||B&B_ZR)reader_go(rd.cur+1);if(B&B_LEFT||B&B_ZL)reader_go(rd.cur-1);if(B&B_A)panel_at(.5f,t?(rd.sy+60)/(t->h*s):0);
	if(I.tup){if(fabsf(over)>60)reader_go(rd.cur+(over<0?1:-1));else if(!moved&&sy<TY){if(sx>=286&&sy<32)overlay=true;else if(sx<36)reader_go(rd.cur-1);else if(sx>284)reader_go(rd.cur+1);else if(t){float w=t->w*s,h=t->h*s,x=w>320?-rd.sx:(320-w)/2,y=h>TY?-rd.sy:(TY-h)/2;panel_at((sx-x)/w,(sy-y)/h);}}over=0;}
	rd.sx=CLAMP(rd.sx,0,mxx);rd.sy=CLAMP(rd.sy,0,mxy);}
static void read_draw(void){
	if(!rd.it){icon(IC_READ,142,34,36,GOLD);text_c(F16,160,78,CREAM,"Nothing open yet");text_c(F12,160,99,MUTE,"Pick a book or a comic from the shelf.");btn(80,120,160,32,"Go to the shelf",IC_SHELF,false);return;}
	if(rd.is_text){rect(0,0,320,TY,HEX(0xf4ead3));for(int i=0;i<8;i++)rect(0,i,320,1,alpha(HEX(0x8a7a62),.10f-.012f*i));reader_draw(12,7,RD_W,RD_H);}
	else{rect(0,0,320,TY,HEX(0x15151a));PageTex*t=reader_tex(rd.cur);if(t&&rd.panel>=0){panel_draw(320,TY,1);char b[32];snprintf(b,32,"%d / %d",rd.panel+1,t->np);static int lp=-1,lc;static float at;if(lp!=rd.panel||lc!=rd.cur){lp=rd.panel;lc=rd.cur;at=app_t;}float w=text_w(F12,b),f=CLAMP((at+1.5f-app_t)*3,0,1);if(f>0){rrect(6,6,w+14,19,9,alpha(BG,.8f*f));text(F12,13,8,alpha(CREAM,f),b);}}else if(t){float s=320.f*rd.zoom/t->w,w=t->w*s,h=t->h*s;clip_y(0,TY);float x=w>320?-floorf(rd.sx):(320-w)/2,y=h>TY?-floorf(rd.sy):floorf((TY-h)/2);image(t->tex,x,y,w,h,0,0,(t->w-.5f)/tex_w(t->tex),(t->h-.5f)/tex_h(t->tex),0xffffffff);clip_y(0,0);}else{text_c(F16,160,86,CREAM,rd.npages?"Loading page":"Opening");for(int i=0;i<3;i++)circle(148+i*12,120,3,alpha(GOLD,.4f+.6f*fmaxf(0,sinf(app_t*6-i))));}}
	if(!rd.is_text&&!overlay){rrect(290,4,26,24,8,alpha(BG,.8f));icon(IC_MENU,295,8,16,CREAM);if(rd.panel>=0){rrect(258,4,26,24,8,alpha(BG,.8f));icon(rd.pclose?IC_MINUS:IC_PLUS,263,8,16,CREAM);}}
	if(rd.npages>1){rect(0,TY-3,320,3,alpha(HEX(0x3a2c22),.35f));rect(0,TY-3,320.f*rd.cur/(rd.npages-1),3,RED);}
	if(overlay){rect(0,0,320,44,alpha(BG,.96f));rect(0,118,320,90,alpha(BG,.96f));btn(12,8,90,28,"Close",IC_SHELF,false);btn(108,8,106,28,rd.it->done?"Finished":"Mark read",IC_TICK,rd.it->done);if(rd.is_text){btn(220,8,40,28,"A-",-1,false);btn(266,8,40,28,"A+",-1,false);}else btn(220,8,86,28,rd.zoom>1.5f?"Fit width":"Zoom in",-1,false);
		text_fit(F16,16,124,288,CREAM,rd.it->title);float k=rd.npages>1?(float)rd.cur/(rd.npages-1):0;rrect(24,160,272,6,3,PANEL);rrect(24,160,272*k,6,3,GOLD);circle(24+272*k,163,8,CREAM);char b[64];snprintf(b,64,"Page %d of %d%s",rd.cur+1,rd.npages,rd.is_text&&rd.loading?"+":"");text_c(F12,160,182,MUTE,b);}}
// ---- TV and music
static float seekv=-1;static int seg[2]; // TV: videos, movies, channels. Music: songs, channels
static bool media_on(bool tv){return pl.open&&pl.it&&(ch_on>=0||IS_VID(pl.it->kind)==tv);}
static void media_tick(bool tv,float dt){
	bool on=media_on(tv);float y=on?95:4;
	if(on){bool v=pl.video;float x0=16,w=288;if(I.touch&&sy>=28&&sy<54&&pl.dur>0)seekv=CLAMP((I.tx-x0)/w,0,1)*pl.dur;else if(I.tup&&seekv>=0){player_seek(seekv);seekv=-1;}else if(!I.touch)seekv=-1;
		if(hit(12,58,36,32))player_next(-1);if(hit(51,58,36,32))player_seek(player_pos()-10);if(hit(90,58,46,32))player_pause(!pl.paused);if(hit(139,58,36,32))player_seek(player_pos()+10);if(hit(178,58,36,32))player_next(1);if(hit(217,58,30,32)){save.shuffle^=1;ui_toast(save.shuffle?"Shuffle is on.":"Shuffle is off.");}
		if(v&&hit(250,58,30,32)){if(!subs_count())ui_toast("No subtitles: add a .srt named like the video");else{subs_next();ui_toast(subs_name());}}
		if(hit(283,58,30,32)){if(v){vw.full=!vw.full;vw.tzoom=1;if(vw.st!=1)room_go(1);}else save.loop^=1;}
		if(!pl.open)return;if(B&B_LEFT)player_seek(player_pos()-10);if(B&B_RIGHT)player_seek(player_pos()+10);if(B&B_B){player_close();ch_on=-1;vw.full=false;vw.tzoom=0;if(tab==TAB_SHELF)room_go(0);vw.tzoom=0;return;}}
	int n=tv?3:2,*g=&seg[!tv];if(chv>=0&&*g==n-1){ch_view_tick(y,206,dt);return;}
	bool sb=!on&&*g!=n-1;if(sb&&hit(280,y,34,24)){shuffle_on(false,tv?PK[*g]:K_MUSIC);return;}int h=seg_hit(y,n,sb?270:308);if(h>=0){*g=h;vel=0;if(h==n-1)chv=-1;return;}if(!on){if(B&B_RIGHT)*g=(*g+1)%n;if(B&B_LEFT)*g=(*g+n-1)%n;}
	if(*g==n-1)ch_list_tick(y+29,206,dt);else list_tick(tv?PK[*g]:K_MUSIC,y+29,206,dt);}
static void media_draw(bool tv){
	bool on=media_on(tv);float y=on?95:4;
	if(on){char t[140];if(ch_on>=0)snprintf(t,140,"%s:  %s",chans[ch_on].name,pl.name);else snprintf(t,140,"%s%s%s",pl.name,pl.artist[0]?"  -  ":"",pl.artist);text_fit(F16,12,6,296,CREAM,t);double p=seekv>=0?seekv:player_pos();float f=pl.dur>0?p/pl.dur:0;char a[16],b[16];mmss(a,p);mmss(b,pl.dur);
		rrect(16,42,288,5,2.5f,PANEL);rrect(16,42,288*f,5,2.5f,GOLD);circle(16+288*f,44.5f,seekv>=0?8:6,CREAM);text(F12,16,25,MUTE,a);text(F12,304-text_w(F12,b),25,MUTE,b);if(!snd_ok)text_c(F12,160,25,RED,"No sound: run DSP1 once");
		btn(12,58,36,32,NULL,IC_PREV,false);btn(51,58,36,32,NULL,IC_REW,false);btn(90,58,46,32,NULL,pl.paused?IC_PLAYING:IC_PAUSE,true);btn(139,58,36,32,NULL,IC_FF,false);btn(178,58,36,32,NULL,IC_NEXT,false);btn(217,58,30,32,NULL,IC_SHUFFLE,save.shuffle);if(pl.video)btn(250,58,30,32,NULL,IC_CC,subs_cur()>=0);btn(283,58,30,32,NULL,pl.video?IC_FULL:IC_LOOP,pl.video?vw.full:save.loop);}
	int n=tv?3:2,g=seg[!tv];if(chv>=0&&g==n-1){ch_view_draw(y,206);return;}
	static const char*a[]={"Videos","Movies","Channels"},*b[]={"Songs","Channels"};int ca[]={kcount[K_VIDEO],kcount[K_MOVIE],nchans},cb[]={kcount[K_MUSIC],nchans};bool sb=!on&&g!=n-1;segs(y,tv?a:b,tv?ca:cb,n,g,sb?270:308);if(sb)btn(280,y,34,24,NULL,IC_SHUFFLE,save.shuffle);
	if(g==n-1)ch_list_draw(y+29,206);else list_draw(tv?PK[g]:K_MUSIC,y+29,206);}
// ---- count
static float bump[2];
static void count_tick(float dt){static float rep;for(int i=0;i<2;i++){int*v=i?&save.comics:&save.books;float y=10+i*68;bool m=press(170,y+10,56,44),p=press(240,y+10,68,44);int d=0;if(hit(170,y+10,56,44)&&hold<.45f)d=-1;if(hit(240,y+10,68,44)&&hold<.45f)d=1;if((m||p)&&hold>.45f){rep+=dt;if(rep>.08f){rep=0;d=p?1:-1;}}if(d){*v=CLAMP(*v+d,0,99999);bump[i]=1;}bump[i]=fmaxf(0,bump[i]-dt*4);}
	static int row;if(B&(B_UP|B_DOWN))row^=1;int*v=row?&save.comics:&save.books;if(B&(B_A|B_RIGHT)){*v=CLAMP(*v+1,0,99999);bump[row]=1;}if(B&(B_LEFT|B_B)){*v=CLAMP(*v-1,0,99999);bump[row]=1;}}
static void count_draw(void){for(int i=0;i<2;i++){float y=10+i*68;rrect(6,y-4,308,64,9,PANEL);icon(i?IC_READ:IC_SHELF,16,y+16,24,GOLD);text(F12,50,y+3,MUTE,i?"Comics I own":"Books I own");char b[16];snprintf(b,16,"%d",i?save.comics:save.books);text(F28,50,y+18-bump[i]*3,CREAM,b);bool m=press(170,y+10,56,44),p=press(240,y+10,68,44);rrect(170,y+10,56,36,8,m?HEX(0x3c6d70):BG);icon(IC_MINUS,188,y+18,20,CREAM);rrect(240,y+10,68,36,8,p?HEX(0xf0c060):GOLD);icon(IC_PLUS,264,y+18,20,BG);}
	int d[2]={0},r[2]={0};for(int i=0;i<nitems;i++)if(items[i].kind<=K_COMIC){if(items[i].done)d[items[i].kind]++;else if(items[i].pos)r[items[i].kind]++;}
	const char*h[4]={"On shelf","Reading","Finished","Pages read"};int c[3][2]={{kcount[0]-kbad[0],kcount[1]-kbad[1]},{r[0],r[1]},{d[0],d[1]}};for(int i=0;i<4;i++){float x=6+i*78;text(F12,x+6,148,MUTE,h[i]);if(i<3){textf(F16,x+6,163,CREAM,"%d / %d",c[i][0],c[i][1]);}else textf(F16,x+6,163,CREAM,"%d",save.pages);}text(F12,12,186,MUTE,"Shown as books / comics on this 3DS");}
// ---- add files and help
static bool store,sure,wgame;static int stsel;static float stscr;static u64 room_,total_;static bool space_ok;
static void space(void){space_ok=plat_space(&room_,&total_)&&total_;}
static void go_store(void){if(wifi_got&&wifi_part<0)lib_rescan();space();store_open();store=true;sure=false;stsel=0;stscr=0;}
static void store_ui_tick(float dt){int n,bad;if(store_tick(&n,&bad)){lib_rescan();store_open();space();sure=false;stsel=0;stscr=0;char m[96];if(bad)snprintf(m,sizeof m,"%d deleted, %d couldn't be deleted.",n,bad);else snprintf(m,sizeof m,"%d file%s deleted.",n,n==1?"":"s");ui_toast(m);return;}
	if(store_busy())return;u64 z;int k=store_marked(&z);
	if(sure){if(hit(30,132,122,36)||(B&B_B))sure=false;else if(hit(168,132,122,36)){sure=false;store_delete();}return;}
	if(hit(252,6,60,26)||(B&B_B)){store=false;store_close();return;}if(k&&hit(12,175,296,28)){sure=true;return;}if(!store_ready())return;int i=nav(store_n(),&stsel,&stscr,72,k?171:206,dt);if(B&B_A&&store_n())i=stsel;if(i>=0){stsel=i;store_mark(i);}}
static void store_draw(void){rect(0,0,320,TY,BG);text(F16,12,9,CREAM,"Storage");btn(252,6,60,26,"Done",-1,true);char a[24],b[24],t[128];u64 z;int k=store_marked(&z);
	if(space_ok){float f=CLAMP((double)(total_-room_)/total_,0,1),m=CLAMP((double)store_mine()/total_,0,f);rrect(12,37,296,9,4.5f,PANEL);rrect(12,37,fmaxf(9,296*f),9,4.5f,MUTE);if(m>0)rrect(12,37,fmaxf(9,296*m),9,4.5f,GOLD);size_text(a,24,room_);size_text(b,24,total_);snprintf(t,sizeof t,"%s free of %s",a,b);text(F12,12,51,CREAM,t);}else text(F12,12,51,MUTE,"The SD card didn't answer.");
	if(store_ready()){size_text(a,24,store_mine());snprintf(t,sizeof t,"Your files: %s",a);}else snprintf(t,sizeof t,"Measuring");text(F12,308-text_w(F12,t),51,GOLD,t);
	if(store_busy()){int d,n;store_progress(&d,&n);text_c(F16,160,100,CREAM,"Deleting");snprintf(t,sizeof t,"%d of %d",d,n);text_c(F12,160,124,MUTE,t);return;}
	float y1=k?171:206;if(!store_n()){text_c(F16,160,100,CREAM,"None of your own files yet");text_c(F12,160,122,MUTE,"The built-in media is part of the app.");}
	else if(store_ready()){int n=store_n();ROWS(n,stscr,72,y1){int kd;u64 s;bool on;const char*ti=store_row(i,&kd,&s,&on);float y=72+i*ROW-stscr;if(i==stsel)rrect(6,y+1,308,ROW-2,6,PANEL);rrect(12,y+6,15,15,4,on?GOLD:HEX(0x2d5a5d));if(on)icon(IC_TICK,13,y+7,13,BG);icon(kd==K_BOOK?IC_SHELF:kd==K_COMIC?IC_READ:kind_icon(kd),34,y+6,15,MUTE);size_text(a,24,s);float w=text_w(F12,a);text(F12,306-w,y+7,MUTE,a);text_fit(F12,56,y+7,242-w,on?GOLD:CREAM,ti);}clip_y(0,0);bar(n,stscr,72,y1);}
	if(k){size_text(a,24,z);snprintf(t,sizeof t,"Delete %d file%s, %s",k,k==1?"":"s",a);btn(12,175,296,28,t,IC_TRASH,false);}
	if(sure){rect(0,0,320,TY,alpha(HEX(0x000000),.6f));rrect(16,52,288,128,10,PANEL);size_text(a,24,z);snprintf(t,sizeof t,"Delete %d file%s?",k,k==1?"":"s");text_c(F16,160,64,CREAM,t);snprintf(t,sizeof t,"%s, gone from the SD card for good.",a);text_c(F12,160,90,CREAM,t);text_c(F12,160,107,MUTE,"Their subtitles and covers go too.");rrect(30,132,122,36,8,press(30,132,122,36)?HEX(0x3c6d70):BG);text_c(F12,91,143,CREAM,"Keep");rrect(168,132,122,36,8,press(168,132,122,36)?HEX(0xe0644a):RED);text_c(F12,229,143,CREAM,"Delete");}}
static void add_tick(void){if(hit(162,174,146,28)){go_store();return;}if(wifi_on&&hit(12,174,146,28)){wgame=true;game_start(2);return;}if(B&(B_B|B_A)||hit(252,6,60,26)){static float asked=-9;if(wifi_part>=0&&app_t-asked>3){asked=app_t;ui_toast("A file is still coming. Tap Done again to stop.");return;}add_open=false;wifi_stop();lib_rescan();return;}if(hit(12,64,296,34)){if(wifi_on)wifi_stop();else if(!wifi_start())ui_toast(wifi_msg);else{if(pl.open&&pl.video)player_pause(true);vw.full=false;}return;}if(hit(12,174,146,28)){save.examples^=1;lib_rescan();}}
static void add_draw(void){rect(0,0,320,TY,BG);text(F16,12,9,CREAM,"Add your files");btn(252,6,60,26,"Done",-1,true);
	text(F12,12,40,MUTE,"From a phone or PC on the same Wi-Fi:");btn(12,64,296,34,wifi_on?"Stop Wi-Fi adding":"Start Wi-Fi adding",IC_UPLOAD,wifi_on);
	if(wifi_on){text(F12,12,104,CREAM,"Open this address in a web browser:");text(F16,12,120,GOLD,wifi_addr);char w[32]="";if(wifi_part>=0&&wifi_wait)snprintf(w,sizeof w,"%d more waiting",wifi_wait);float q=text_w(F12,w);text(F12,308-q,143,GOLD,w);text_fit(F12,12,143,288-q,wifi_part>=0?CREAM:MUTE,wifi_msg);if(wifi_part>=0){rrect(12,161,296,6,3,PANEL);rrect(12,161,fmaxf(6,296*wifi_part),6,3,GOLD);}}
	else{text(F12,12,106,MUTE,"Or copy to /3ds/MiidiaCenter on the SD card, in");text(F12,12,122,CREAM,"books  comics  videos  movies  music");text(F12,12,139,MUTE,"Cover: a JPG named like the book.");text(F12,12,154,MUTE,"Subtitles: the web page writes them, or add a .srt.");}
	if(wifi_on)btn(12,174,146,28,"Play Brick Break",IC_PLAY,false);else btn(12,174,146,28,save.examples?"Hide built-in media":"Show built-in media",-1,false);{static float next;static u64 r;static bool ok;if(app_t>=next){u64 t;next=app_t+(wifi_on?1:5);if(wifi_on)r=wi.room,ok=r>0;else ok=plat_space(&r,&t);}char a[24],t[48];size_text(a,24,r);snprintf(t,sizeof t,"Storage: %s free",a);btn(162,174,146,28,ok?t:"Storage",-1,false);}}
static void help_draw(void){rect(0,0,320,240,BG);text(F16,12,8,CREAM,"Buttons");btn(252,6,60,26,"Back",-1,true);static const char*r[][2]={{"L / R","turn the room left or right"},{"Circle Pad","look around freely"},{"X","step closer, or fill the screen"},{"Y","let the room revolve by itself"},{"START","play or pause"},{"Control Pad","choose, turn pages, skip 10 s"},{"A / B","open or zoom a panel / go back"},{"SELECT","settings"},{"START+SELECT","close the app"}};for(int i=0;i<9;i++){text(F12,12,40+i*21,GOLD,r[i][0]);text(F12,112,40+i*21,CREAM,r[i][1]);}}
#define NSET 6
#define SH_ 30
static int setsel;static bool gfx_open;static int gsel;
// ---- graphics: what each choice costs is up to the console, so there is a speed display to compare them with
#define NGFX 7
static const char gp[3][5]={{0,0,0,0,0},{1,0,0,0,0},{1,1,1,1,1}}; // room, flat, slow, plain, vfull
static int gfx_preset(void){for(int i=0;i<3;i++)if(save.room==gp[i][0]&&save.flat==gp[i][1]&&save.slow==gp[i][2]&&save.plain==gp[i][3]&&save.vfull==gp[i][4])return i;return 3;}
static void gfx_flip(int i){if(i==0){int p=(gfx_preset()+1)%4%3;save.room=gp[p][0];save.flat=gp[p][1];save.slow=gp[p][2];save.plain=gp[p][3];save.vfull=gp[p][4];}int*v[]={NULL,&save.room,&save.flat,&save.slow,&save.plain,&save.vfull,&save.meter};if(i)*v[i]^=1;gfx_rate(save.slow?30:60);lib_save();}
static void gfx_tick(void){if(hit(252,6,60,26)||(B&(B_B|B_SELECT))){gfx_open=false;return;}if(B&B_UP)gsel=(gsel+NGFX-1)%NGFX;if(B&B_DOWN)gsel=(gsel+1)%NGFX;if(B&(B_A|B_LEFT|B_RIGHT))gfx_flip(gsel);for(int i=0;i<NGFX;i++)if(hit(8,38+i*26,304,24)){gsel=i;gfx_flip(i);return;}}
static void gfx_draw_(void){rect(0,0,320,240,BG);text(F16,12,9,CREAM,"Graphics");btn(252,6,60,26,"Back",-1,true);static const char*ps[]={"Best looks","Balanced","Fastest","My mix"},*n[]={"Preset","Room","3D effect","Frame rate","Small effects","Videos open","Speed display"},*d[]={"sets all below","3D or pictures","draws it all twice","30 saves battery","clouds and stars","full is lighter","frames and load"};
	const char*v[]={ps[gfx_preset()],save.room?"Pre-rendered":"Full 3D",save.flat?"Off":"On",save.slow?"30":"60",save.plain?"Off":"On",save.vfull?"Full screen":"In the room",save.meter?"On":"Off"};bool on[]={true,save.room,!save.flat,!save.slow,!save.plain,save.vfull,save.meter};
	for(int i=0;i<NGFX;i++){float y=38+i*26;rrect(8,y,304,24,8,i==gsel?HEX(0x2d5a5d):PANEL);text(F12,18,y+4,CREAM,n[i]);text(F12,108,y+4,MUTE,d[i]);rrect(214,y+3,92,18,9,on[i]?GOLD:BG);text_c(F12,260,y+4,on[i]?BG:CREAM,v[i]);}
	text_c(F12,160,222,MUTE,"Tap a line to change it.");}
static void set_flip(int i){if(i==0){save.examples^=1;lib_rescan();ui_toast(save.examples?"Built-in media is back.":"Built-in media is hidden.");}else if(i==1){if(!save.subs){save.subs=1;save.subsize=0;}else if(!save.subsize)save.subsize=1;else save.subs=0;}else if(i==2)save.lid^=1;else if(i==3)save.sun^=1;else if(i==4){set_open=false;go_store();}else gfx_open=true;lib_save();}
static void set_tick(void){if(gfx_open){gfx_tick();return;}if(hit(170,6,76,26)||(B&B_Y)){help_open=true;return;}if(hit(252,6,60,26)||(B&(B_B|B_SELECT))){set_open=false;return;}if(B&B_UP)setsel=(setsel+NSET-1)%NSET;if(B&B_DOWN)setsel=(setsel+1)%NSET;if(B&B_A)set_flip(setsel);for(int i=0;i<NSET;i++)if(hit(8,38+i*SH_,304,SH_-3)){setsel=i;set_flip(i);return;}}
static void set_draw(void){if(gfx_open){gfx_draw_();return;}rect(0,0,320,240,BG);text(F16,12,9,CREAM,"Settings");btn(170,6,76,26,"Buttons",-1,false);btn(252,6,60,26,"Done",-1,true);
	const char*n[NSET]={"Built-in media","Subtitles","Music with the lid closed","Sun","Storage","Graphics"},*d[NSET]={"sample books, films and songs","from a .srt, or in the MP4","plug in headphones","the sky and light in the room","free space, and deleting files","speed, pre-rendered room, 3D"},*v[NSET]={save.examples?"Shown":"Hidden",!save.subs?"Off":save.subsize?"Large":"Normal",save.lid?"On":"Off",save.sun?"Real time":"Evening","Open","Open"};bool on[NSET]={save.examples,save.subs,save.lid,save.sun,false,false};
	for(int i=0;i<NSET;i++){float y=38+i*SH_;rrect(8,y,304,SH_-3,8,i==setsel?HEX(0x2d5a5d):PANEL);text(F12,18,y,CREAM,n[i]);text(F12,18,y+12,MUTE,d[i]);rrect(238,y+3,66,21,10.5f,on[i]?GOLD:BG);text_c(F12,271,y+6,on[i]?BG:CREAM,v[i]);}
	text_c(F12,160,223,MUTE,APP_NAME" "VERSION);}
void lib_rescan(void){sheet=NULL;pick=-1;ch_on=-1;vw.full=false;vw.tzoom=0;if(tab==TAB_SHELF)room_go(0);reader_close();player_close();lib_save();lib_scan();}
void ui_tick(Input*in,float dt){
	I=*in;B=in->down;toast_t-=dt;if(I.tdown){sx=I.tx;sy=I.ty;px=sx;py=sy;moved=false;hold=0;vel=0;}else if(I.touch){hold+=dt;if(abs(I.tx-sx)>8||abs(I.ty-sy)>8)moved=true;}
	if(help_open){if(B||I.tup)help_open=false;goto end;}
	if(set_open){set_tick();goto end;}
	if(store){store_ui_tick(dt);goto end;}
	if(wgame&&!wifi_on)wgame=false;if(wgame){if(!moved&&sy>=TY&&I.tup&&I.ty>=TY-8)game_state=0;else if(!((I.touch||I.tup)&&sy>=TY))game_tick(&I,dt,TY);if(!game_state)wgame=false;goto end;}
	if(add_open){add_tick();goto end;}
	if(sheet){sheet_tick(dt);goto end;}if(pick>=0&&chv>=0){pick_tick(dt);goto end;}
	if(B&B_SELECT){set_open=true;goto end;}
	if(B&B_L)room_go(((int)roundf(vw.tyaw/(PI_F/2))-1)&3),vw.tzoom=0,vw.full=false;if(B&B_R)room_go(((int)roundf(vw.tyaw/(PI_F/2))+1)&3),vw.tzoom=0,vw.full=false;
	if(B&B_Y){vw.spin=!vw.spin;if(!vw.spin)room_go(vw.st);}
	if(B&B_X){vw.spin=false;room_go(vw.st);bool can=(vw.st==1&&pl.open&&pl.video)||(rd.it&&!rd.is_text&&tab==TAB_READ&&vw.st==0&&!(pl.open&&pl.video));bool bk=can&&vw.st==0;if(vw.full){vw.full=false;vw.tzoom=0;}else if(bk)vw.full=true;else if(vw.tzoom<.5f)vw.tzoom=1;else if(can)vw.full=true;else vw.tzoom=0;}
	if(B&B_START&&pl.open)player_pause(!pl.paused);
	if(I.tdown&&I.ty>=TY){int t=I.tx*TAB_N/320;moved=true;ui_tab(CLAMP(t,0,TAB_N-1));goto end;}
	if(sy<TY||!I.touch)switch(tab){case TAB_SHELF:shelf_tick(dt);break;case TAB_READ:read_tick(dt);break;case TAB_TV:media_tick(true,dt);break;case TAB_MUSIC:media_tick(false,dt);break;case TAB_COUNT:count_tick(dt);break;}
	game_tick(tab==TAB_PLAY&&sy<=TY+40?&I:NULL,dt,TY);
end:px=I.tx;py=I.ty;}
void ui_draw(void){
	gfx_target(SCR_BOTTOM,BG);gfx_ortho();if(help_open||set_open){if(help_open)help_draw();else set_draw();goto toast;}
	if(wgame){game_draw();rect(0,TY,320,32,HEX(0x0a1c1e));icon(IC_BACK,10,TY+8,16,CREAM);text(F12,32,TY+9,CREAM,"Back");float q=CLAMP(wifi_part,0,1);rrect(84,TY+12,176,8,4,PANEL);if(wifi_part>=0)rrect(84,TY+12,fmaxf(8,176*q),8,4,GOLD);char b[24]="idle";if(wifi_part>=0)snprintf(b,sizeof b,"%d%%",(int)(q*100));text(F12,308-text_w(F12,b),TY+9,MUTE,b);goto toast;}
	switch(tab){case TAB_SHELF:shelf_draw();break;case TAB_READ:read_draw();break;case TAB_TV:media_draw(true);break;case TAB_MUSIC:media_draw(false);break;case TAB_PLAY:game_draw();break;case TAB_COUNT:count_draw();break;}
	if(store)store_draw();else if(add_open)add_draw();if(sheet)sheet_draw();else if(pick>=0&&chv>=0)pick_draw();
	rect(0,TY,320,32,HEX(0x0a1c1e));static const char*n[]={"Shelf","Read","TV","Music","Play","Count"};float w=320.f/TAB_N;for(int i=0;i<TAB_N;i++){float x=i*w;bool on=i==tab;if(on)rrect(x+3,TY+2,w-6,28,7,GOLD);u32 c=on?BG:MUTE;icon(3>i?i:i,x+w/2-8,TY+2,16,c);text_c(F12,x+w/2,TY+16,c,n[i]);if(!on&&((i==TAB_TV&&pl.open&&pl.video)||(i==TAB_MUSIC&&pl.open&&!pl.video))&&!pl.paused)circle(x+w-10,TY+8,3,RED);}
toast:
	if(toast_t>0){float a=CLAMP(toast_t*3,0,1),tw=fminf(text_w(F12,toast),284);rrect(160-tw/2-12,172,tw+24,26,13,alpha(CREAM,a));text_fit(F12,160-tw/2,177,tw+1,alpha(BG,a),toast);}
	batch_end();}
// ---- app
void app_init(void){boot_step("fonts");draw_init();boot_step("media lists");lib_scan();if(save.room<0)save.room=plat_is_new?0:1;gfx_rate(save.slow?30:60);room_init();boot_step("background work");plat_worker_start(player_step,pages_step);room_go(0);}
void app_tick(Input*in,float dt){app_t+=dt;if(wifi_on){player_tick();ui_tick(in,dt);return;}reader_tick(dt);cover_tick();player_tick();ui_tick(in,dt);room_mode();sun_tick();room_tick(dt,in->cx,in->cy);}
// while files come in, the screens are drawn four times a second unless something is touched or the game is on
bool app_rest(Input*in){static float next;if(!wifi_on||wgame||in->touch||in->tup||in->down||in->held||app_t>=next||next>app_t+1){next=app_t+.25f;return false;}return true;}
void app_draw(void){if(wifi_on){incoming_draw(SCR_LEFT);if(gfx_slider()>.01f)incoming_draw(SCR_RIGHT);ui_draw();return;}room_draw(SCR_LEFT);if(gfx_slider()>.01f)room_draw(SCR_RIGHT);ui_draw();}
void app_exit(void){wifi_stop();reader_close();player_close();lib_save();plat_worker_stop();pages_exit();}
