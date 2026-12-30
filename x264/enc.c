// Encodes one piece of a film with x264. Built to WebAssembly by build.sh; x264 is GPL 2 or later.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "x264.h"
#define API(n) __attribute__((export_name(#n)))
static x264_t *h; static x264_picture_t in; static int W,H; static uint8_t *rgba;
static uint8_t *out; static int olen,ocap; static int tab[4096][2],ntab;   // size and key flag of each picture
static uint8_t head[512]; static int hlen;
API(open_enc) uint8_t *open_enc(int w,int ht,int fps1000,float crf,int maxk,int level,int preset){
	static const char *P[]={"veryfast","faster","fast","medium"};
	x264_param_t p; x264_param_default_preset(&p,P[preset&3],NULL);
	p.i_threads=1; p.i_lookahead_threads=1; p.b_sliced_threads=0; p.b_deterministic=1;
	p.i_width=W=w; p.i_height=H=ht; p.i_csp=X264_CSP_I420; p.i_log_level=X264_LOG_NONE;
	p.i_fps_num=fps1000; p.i_fps_den=1000; p.b_vfr_input=0; p.i_keyint_max=1000; p.b_repeat_headers=0; p.b_annexb=0; p.b_aud=0;
	p.i_bframe=0; p.i_frame_reference=2; p.i_level_idc=level;
	p.vui.i_colmatrix=6; p.vui.i_colorprim=6; p.vui.i_transfer=6; p.vui.b_fullrange=0;
	p.rc.i_rc_method=X264_RC_CRF; p.rc.f_rf_constant=crf; p.rc.i_vbv_max_bitrate=maxk; p.rc.i_vbv_buffer_size=maxk*2;
	x264_param_apply_profile(&p,"baseline");
	if(h) x264_encoder_close(h);
	h=x264_encoder_open(&p); if(!h) return 0;
	x264_picture_clean(&in); x264_picture_alloc(&in,X264_CSP_I420,w,ht);
	rgba=realloc(rgba,w*ht*4); olen=ntab=0;
	x264_nal_t *n; int c; x264_encoder_headers(h,&n,&c); hlen=0;
	for(int i=0;i<c;i++) if(n[i].i_type==NAL_SPS||n[i].i_type==NAL_PPS){ memcpy(head+hlen,n[i].p_payload,n[i].i_payload); hlen+=n[i].i_payload; }
	return rgba;
}
static int run(x264_picture_t *p){
	x264_nal_t *n; int c; x264_picture_t o; int s=x264_encoder_encode(h,&n,&c,p,&o); if(s<=0) return s;
	int k=0,a=olen; if(olen+s>ocap) out=realloc(out,ocap=(olen+s)*2);
	for(int i=0;i<c;i++) if(n[i].i_type!=NAL_SEI){ memcpy(out+olen,n[i].p_payload,n[i].i_payload); olen+=n[i].i_payload; k|=n[i].i_type==NAL_SLICE_IDR; }
	if(ntab<4096){ tab[ntab][0]=olen-a; tab[ntab++][1]=k; } return s;
}
API(add) int add(int i){
	for(int y=0;y<H;y++){ const uint8_t *s=rgba+y*W*4; uint8_t *d=in.img.plane[0]+y*in.img.i_stride[0];
		for(int x=0;x<W;x++) d[x]=(66*s[x*4]+129*s[x*4+1]+25*s[x*4+2]+4224)>>8; }
	for(int y=0;y<H/2;y++){ const uint8_t *s=rgba+y*2*W*4,*t=s+W*4; uint8_t *u=in.img.plane[1]+y*in.img.i_stride[1],*v=in.img.plane[2]+y*in.img.i_stride[2];
		for(int x=0;x<W/2;x++){ const int q=x*8; int r=s[q]+s[q+4]+t[q]+t[q+4],g=s[q+1]+s[q+5]+t[q+1]+t[q+5],b=s[q+2]+s[q+6]+t[q+2]+t[q+6];
			u[x]=(-38*r-74*g+112*b+131584)>>10; v[x]=(112*r-94*g-18*b+131584)>>10; } }
	in.i_pts=i; in.i_type=i?X264_TYPE_AUTO:X264_TYPE_IDR; return run(&in);
}
API(finish) int finish(void){ while(x264_encoder_delayed_frames(h)) if(run(0)<0) break; x264_encoder_close(h); h=0; x264_picture_clean(&in); return ntab; }
API(out_ptr) uint8_t *out_ptr(void){return out;} API(out_len) int out_len(void){return olen;}
API(tab_ptr) int *tab_ptr(void){return tab[0];}
API(head_ptr) uint8_t *head_ptr(void){return head;} API(head_len) int head_len(void){return hlen;}
