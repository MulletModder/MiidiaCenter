#ifdef __3DS__
#include "gfx_common.h"
#include <citro3d.h>
#include "vshader_shbin.h"
struct Tex { C3D_Tex t; int fmt; };
static C3D_RenderTarget *rt[3]; static DVLB_s *dvlb; static shaderProgram_s prog; static int uMvp;
static Vtx *ring[2]; static int ringi, used; static C3D_Mtx proj, mv; static int cur, curflags=-1; static Tex *curtex; static int texstate=-1; static bool dirty; static bool y2r;
static struct { Vtx *v; int n; } st[12]; static int nst;
#define XFER (GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_RAW_COPY(0)|GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8)|GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))
void gfx_init(void) {
	gfxSet3D(true); C3D_Init(C3D_DEFAULT_CMDBUF_SIZE*2);
	rt[0]=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8); rt[1]=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8); rt[2]=C3D_RenderTargetCreate(240,320,GPU_RB_RGBA8,GPU_RB_DEPTH16);
	C3D_RenderTargetSetOutput(rt[0],GFX_TOP,GFX_LEFT,XFER); C3D_RenderTargetSetOutput(rt[1],GFX_TOP,GFX_RIGHT,XFER); C3D_RenderTargetSetOutput(rt[2],GFX_BOTTOM,GFX_LEFT,XFER);
	dvlb=DVLB_ParseFile((u32*)vshader_shbin,vshader_shbin_size); shaderProgramInit(&prog); shaderProgramSetVsh(&prog,&dvlb->DVLE[0]); C3D_BindProgram(&prog);
	uMvp=shaderInstanceGetUniformLocation(prog.vertexShader,"mvp");
	C3D_AttrInfo *a=C3D_GetAttrInfo(); AttrInfo_Init(a); AttrInfo_AddLoader(a,0,GPU_FLOAT,3); AttrInfo_AddLoader(a,1,GPU_FLOAT,2); AttrInfo_AddLoader(a,2,GPU_UNSIGNED_BYTE,4);
	for(int i=0;i<2;i++) ring[i]=linearAlloc(VMAX*sizeof(Vtx));
	C3D_CullFace(GPU_CULL_NONE); y2r=!boot_safe&&R_SUCCEEDED(y2rInit());
}
void gfx_exit(void) { if(y2r) y2rExit(); C3D_Fini(); gfxExit(); }
// waits for the graphics chip, but not for ever: a frozen chip gives a message instead of a black screen
bool gfx_frame_begin(void) { if(plat_dead) return false; u64 t=svcGetSystemTick(); C3D_FrameSync();
	while(!C3D_FrameBegin(C3D_FRAME_NONBLOCK)){ if(svcGetSystemTick()-t>5ULL*SYSCLOCK_ARM11){ boot_fail("The graphics chip stopped answering."); return false; } svcSleepThread(200000); } ringi^=1; used=0; curflags=-1; texstate=-1; curtex=NULL; return true; }
void gfx_frame_end(void) { if(used) GSPGPU_FlushDataCache(ring[ringi],used*sizeof(Vtx)); C3D_FrameEnd(0); }
void gfx_target(int s, u32 c) { cur=s; C3D_RenderTargetClear(rt[s],C3D_CLEAR_ALL,((c&255)<<24)|((c>>8&255)<<16)|((c>>16&255)<<8)|255,0); C3D_FrameDrawOn(rt[s]); dirty=true; }
void gfx_persp(float f, float iod) { Mtx_PerspStereoTilt(&proj,f*PI_F/180.f,400.f/240.f,0.05f,20.f,iod,1.9f,false); dirty=true; }
void gfx_ortho(void) { Mtx_OrthoTilt(&proj,0,cur==SCR_BOTTOM?320:400,240,0,-1,1,true); Mtx_Identity(&mv); dirty=true; }
void gfx_mtx(const float m[12]) { for(int r=0;r<3;r++){ mv.r[r].x=m[r*4]; mv.r[r].y=m[r*4+1]; mv.r[r].z=m[r*4+2]; mv.r[r].w=m[r*4+3]; } mv.r[3]=FVec4_New(0,0,0,1); dirty=true; }
static void setup(Tex *t, int fl) {
	if(dirty){ C3D_Mtx m; Mtx_Multiply(&m,&proj,&mv); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,uMvp,&m); dirty=false; }
	int ts=!t?0:t->fmt==TEX_A8?2:1;
	if(t&&t!=curtex){ C3D_TexBind(0,&t->t); curtex=t; }
	if(ts!=texstate){ texstate=ts; C3D_TexEnv *e=C3D_GetTexEnv(0); C3D_TexEnvInit(e);
		if(ts==0){ C3D_TexEnvSrc(e,C3D_Both,GPU_PRIMARY_COLOR,0,0); C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE); }
		else if(ts==1){ C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0); C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE); }
		else { C3D_TexEnvSrc(e,C3D_RGB,GPU_PRIMARY_COLOR,0,0); C3D_TexEnvFunc(e,C3D_RGB,GPU_REPLACE); C3D_TexEnvSrc(e,C3D_Alpha,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0); C3D_TexEnvFunc(e,C3D_Alpha,GPU_MODULATE); } }
	if(fl!=curflags){ curflags=fl; C3D_DepthTest(fl&G_DEPTH,GPU_GEQUAL,(fl&G_NOWRITE)||!(fl&G_DEPTH)?GPU_WRITE_COLOR:GPU_WRITE_ALL);
		if(fl&G_OPAQUE) C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO); else if(fl&G_ADD) C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE,GPU_ZERO,GPU_ONE); else C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA); }
}
static void arrays(const Vtx *base, int n) { C3D_BufInfo *b=C3D_GetBufInfo(); BufInfo_Init(b); BufInfo_Add(b,base,sizeof(Vtx),3,0x210); C3D_DrawArrays(GPU_TRIANGLES,0,n); }
void gfx_draw(Tex *t, int fl, const Vtx *v, int n) { if(n<=0||used+n>VMAX) return; setup(t,fl); Vtx *d=ring[ringi]+used; memcpy(d,v,n*sizeof(Vtx)); used+=n; arrays(d,n); }
int gfx_static(const Vtx *v, int n) { st[nst].v=linearAlloc(n*sizeof(Vtx)); st[nst].n=n; memcpy(st[nst].v,v,n*sizeof(Vtx)); GSPGPU_FlushDataCache(st[nst].v,n*sizeof(Vtx)); return nst++; }
void gfx_draw_static(int i, Tex *t, int fl) { setup(t,fl); arrays(st[i].v,st[i].n); }
void gfx_draw_mix(int i, Tex *a, Tex *b, float k, u32 tint, int fl) {
	setup(a,fl); C3D_TexEnv *e=C3D_GetTexEnv(0); C3D_TexEnvInit(e); int n=1;
	if(b){ C3D_TexBind(1,&b->t); C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE1,GPU_TEXTURE0,GPU_CONSTANT); C3D_TexEnvFunc(e,C3D_Both,GPU_INTERPOLATE); C3D_TexEnvColor(e,(u32)(CLAMP(k,0,1)*255)*0x01010101u); }
	else { C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,0,0); C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE); }
	e=C3D_GetTexEnv(n); C3D_TexEnvInit(e); C3D_TexEnvSrc(e,C3D_Both,GPU_PREVIOUS,GPU_CONSTANT,0); C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE); C3D_TexEnvColor(e,tint);
	arrays(st[i].v,st[i].n); C3D_TexEnvInit(C3D_GetTexEnv(n)); texstate=-1;
}
float gfx_slider(void) { static bool on=true; if(on==(bool)save.flat){ on=!save.flat; gfxSet3D(on); } return on?osGet3DSliderState():0; }
void gfx_rate(int fps) { C3D_FrameRate(fps); }
void gfx_load(float *cpu, float *gpu) { *cpu=C3D_GetProcessingTime(); *gpu=C3D_GetDrawingTime(); }
Tex *tex_new(int w, int h, int fmt) { Tex *t=calloc(1,sizeof(Tex)); if(!t) return NULL; t->fmt=fmt; if(!C3D_TexInit(&t->t,w,h,fmt==TEX_A8?GPU_A8:fmt==TEX_4444?GPU_RGBA4:fmt==TEX_5551?GPU_RGBA5551:GPU_RGB565)){ free(t); return NULL; } C3D_TexSetFilter(&t->t,GPU_LINEAR,GPU_LINEAR); C3D_TexSetWrap(&t->t,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE); memset(t->t.data,0,t->t.size); C3D_TexFlush(&t->t); return t; }
void tex_free(Tex *t) { if(t){ C3D_TexDelete(&t->t); if(curtex==t) curtex=NULL; free(t); } }
int tex_w(Tex *t){return t->t.width;} int tex_h(Tex *t){return t->t.height;}
static const u8 mort[8]={0,1,4,5,16,17,20,21};
void tex_put(Tex *t, const void *px, int w, int h, int st_) {
	int W=t->t.width; if(w>W)w=W; if(h>t->t.height)h=t->t.height;
	for(int y=0;y<h;y++){ int ty=(y>>3)*W*8, my=mort[y&7]*2;
		if(t->fmt!=TEX_A8){ u16 *d=(u16*)t->t.data+ty; const u16 *s=(const u16*)px+y*st_; for(int x=0;x<w;x++) d[(x>>3)*64+mort[x&7]+my]=s[x]; }
		else { u8 *d=(u8*)t->t.data+ty; const u8 *s=(const u8*)px+y*st_; for(int x=0;x<w;x++) d[(x>>3)*64+mort[x&7]+my]=s[x]; } }
	C3D_TexFlush(&t->t);
}
// The 3DS has a colour converter chip (Y2R) that writes texture tiles directly.
void tex_yuv(Tex *t, const u8 *const p[3], const int s[3], int w, int h) {
	int W=t->t.width; w&=~7; h&=~7; if(w>W)w=W; if(h>t->t.height)h=t->t.height&~7;
	if(y2r){
		Y2RU_ConversionParams c={0}; c.input_format=INPUT_YUV420_INDIV_8; c.output_format=OUTPUT_RGB_16_565; c.rotation=ROTATION_NONE; c.block_alignment=BLOCK_8_BY_8; c.input_line_width=w; c.input_lines=h; c.standard_coefficient=COEFFICIENT_ITU_R_BT_601_SCALING; c.alpha=0xff;
		bool busy=false; Y2RU_StopConversion(); for(int i=0;i<50;i++){ Y2RU_IsBusyConversion(&busy); if(!busy) break; svcSleepThread(100000); }
		Handle ev=0; Result r=Y2RU_SetConversionParams(&c);
		if(R_SUCCEEDED(r)) r=Y2RU_SetTransferEndInterrupt(true);
		if(R_SUCCEEDED(r)) r=Y2RU_GetTransferEndEvent(&ev);
		if(R_SUCCEEDED(r)){
			svcClearEvent(ev);
			for(int i=0;i<3;i++) svcFlushProcessDataCache(CUR_PROCESS_HANDLE,(u32)p[i],s[i]*(i?h/2:h));
			r|=Y2RU_SetSendingY(p[0],w*h,w,s[0]-w); r|=Y2RU_SetSendingU(p[1],w*h/4,w/2,s[1]-w/2); r|=Y2RU_SetSendingV(p[2],w*h/4,w/2,s[2]-w/2);
			r|=Y2RU_SetReceiving(t->t.data,w*h*2,w*8*2,(W-w)*8*2);
			if(R_SUCCEEDED(r)) r=Y2RU_StartConversion();
			if(R_SUCCEEDED(r)) r=svcWaitSynchronization(ev,40000000LL)==0?0:-1;
		}
		if(ev) svcCloseHandle(ev);
		if(R_SUCCEEDED(r)) { GSPGPU_InvalidateDataCache(t->t.data,t->t.size); return; }
		y2r=false;   // fall back to the CPU from now on
	}
	for(int y=0;y<h;y++){ const u8 *Y=p[0]+y*s[0],*U=p[1]+(y>>1)*s[1],*V=p[2]+(y>>1)*s[2]; u16 *d=(u16*)t->t.data+(y>>3)*W*8; int my=mort[y&7]*2;
		for(int x=0;x<w;x++){ int c=298*(Y[x]-16)+128,u=U[x>>1]-128,v=V[x>>1]-128; int r=(c+409*v)>>8,g=(c-100*u-208*v)>>8,b=(c+516*u)>>8; r=CLAMP(r,0,255);g=CLAMP(g,0,255);b=CLAMP(b,0,255); d[(x>>3)*64+mort[x&7]+my]=(r>>3)<<11|(g>>2)<<5|b>>3; } }
	C3D_TexFlush(&t->t);
}
#endif
