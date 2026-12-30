// JPEG, PNG and WebP pages, shrunk while decoding so big scans fit in memory
#include "app.h"
#include <jpeglib.h>
#include <png.h>
#include <setjmp.h>
#include "webp/decode.h"
// box filter: feed source rows in, RGB565 rows come out
typedef struct{int sw,sh,dw,dh,stride;u16*out;u32*acc;u16*cx;int x0,y0;}Shrink;Panel*img_crop;
static bool sh_init(Shrink*s,int w,int h,int mw,int mh,u16*out){int x0=0,y0=0;if(img_crop){x0=CLAMP((int)(img_crop->x*w),0,w-1);y0=CLAMP((int)(img_crop->y*h),0,h-1);w=CLAMP((int)(img_crop->w*w+.5f),1,w-x0);h=CLAMP((int)(img_crop->h*h+.5f),1,h-y0);}float k=fminf(1,fminf((float)mw/w,(float)mh/h));*s=(Shrink){w,h,CLAMP((int)(w*k+.5f),1,mw),CLAMP((int)(h*k+.5f),1,mh),mw,out};s->x0=x0;s->y0=y0;s->acc=calloc(s->dw*4,4);s->cx=malloc(w*2);if(!s->acc||!s->cx)return false;for(int x=0;x<w;x++)s->cx[x]=(u64)x*s->dw/w;return true;}
static void sh_row(Shrink*s,int y,const u8*p,int bpp){y-=s->y0;if(y<0||y>=s->sh)return;p+=s->x0*bpp;for(int x=0;x<s->sw;x++,p+=bpp){u32*a=s->acc+s->cx[x]*4;a[0]+=p[0];a[1]+=p[1];a[2]+=p[2];a[3]++;}int oy=(u64)y*s->dh/s->sh,ny=(u64)(y+1)*s->dh/s->sh;if(ny!=oy||y==s->sh-1){u16*d=s->out+oy*s->stride;for(int x=0;x<s->dw;x++){u32*a=s->acc+x*4;u32 n=a[3]?a[3]:1;d[x]=(a[0]/n>>3)<<11|(a[1]/n>>2)<<5|a[2]/n>>3;}memset(s->acc,0,s->dw*16);}}
static void sh_free(Shrink*s){free(s->acc);free(s->cx);}
struct jerr{struct jpeg_error_mgr m;jmp_buf j;};static void jdie(j_common_ptr c){longjmp(((struct jerr*)c->err)->j,1);}static void jquiet(j_common_ptr c,int l){}
static bool do_jpeg(const u8*d,size_t n,int mw,int mh,u16*out,int*w,int*h){
	struct jpeg_decompress_struct c;struct jerr e;static Shrink s;u8*volatile row=NULL;memset(&s,0,sizeof s);c.err=jpeg_std_error(&e.m);e.m.error_exit=jdie;e.m.emit_message=jquiet;
	if(setjmp(e.j)){jpeg_destroy_decompress(&c);free(row);sh_free(&s);return false;}
	jpeg_create_decompress(&c);jpeg_mem_src(&c,(u8*)d,n);jpeg_read_header(&c,TRUE);if(c.jpeg_color_space==JCS_CMYK||c.jpeg_color_space==JCS_YCCK)c.out_color_space=JCS_CMYK;else c.out_color_space=JCS_RGB;
	c.scale_num=1;c.scale_denom=1;
	{float k=fminf(mw/(c.image_width*(img_crop?img_crop->w:1)),mh/(c.image_height*(img_crop?img_crop->h:1)));while(c.scale_denom<8&&1.f/(c.scale_denom*2)>=k*.98f)c.scale_denom*=2;}
	c.dct_method=JDCT_IFAST;c.do_fancy_upsampling=FALSE;jpeg_start_decompress(&c);if(!sh_init(&s,c.output_width,c.output_height,mw,mh,out))longjmp(e.j,1);row=malloc(c.output_width*4);if(!row)longjmp(e.j,1);
	while(c.output_scanline<c.output_height&&(int)c.output_scanline<s.y0+s.sh){int y=c.output_scanline;u8*r=row;jpeg_read_scanlines(&c,&r,1);if(c.output_components==4)for(u32 x=0;x<c.output_width;x++){int k=r[x*4+3];r[x*4]=r[x*4]*k/255;r[x*4+1]=r[x*4+1]*k/255;r[x*4+2]=r[x*4+2]*k/255;}sh_row(&s,y,row,c.output_components);}
	*w=s.dw;*h=s.dh;if(c.output_scanline>=c.output_height)jpeg_finish_decompress(&c);jpeg_destroy_decompress(&c);free(row);sh_free(&s);return true;}
typedef struct{const u8*d;size_t n,p;}PM;static void prd(png_structp p,png_bytep o,size_t k){PM*m=png_get_io_ptr(p);if(m->p+k>m->n)png_error(p,"eof");memcpy(o,m->d+m->p,k);m->p+=k;}static void pwarn(png_structp p,png_const_charp s){}
static bool do_png(const u8*d,size_t n,int mw,int mh,u16*out,int*w,int*h){
	PM m={d,n,0};png_structp p=png_create_read_struct(PNG_LIBPNG_VER_STRING,NULL,NULL,pwarn);png_infop i=png_create_info_struct(p);static Shrink s;memset(&s,0,sizeof s);u8*volatile buf=NULL;
	if(setjmp(png_jmpbuf(p))){png_destroy_read_struct(&p,&i,NULL);free(buf);sh_free(&s);return false;}
	png_set_read_fn(p,&m,prd);png_read_info(p,i);int W=png_get_image_width(p,i),H=png_get_image_height(p,i);png_set_expand(p);png_set_strip_16(p);png_set_gray_to_rgb(p);png_color_16 bg={0,255,255,255,255};if(png_get_color_type(p,i)&PNG_COLOR_MASK_ALPHA||png_get_valid(p,i,PNG_INFO_tRNS))png_set_background(p,&bg,PNG_BACKGROUND_GAMMA_SCREEN,0,1);
	int pass=png_set_interlace_handling(p);png_read_update_info(p,i);int rb=png_get_rowbytes(p,i),bpp=png_get_channels(p,i);if(!sh_init(&s,W,H,mw,mh,out))png_error(p,"mem");
	if(pass>1){if((u64)rb*H>24u<<20)png_error(p,"big");buf=malloc(rb*H);if(!buf)png_error(p,"mem");for(int k=0;k<pass;k++)for(int y=0;y<H;y++)png_read_row(p,buf+y*rb,NULL);for(int y=0;y<H;y++)sh_row(&s,y,buf+y*rb,bpp);}
	else{buf=malloc(rb);if(!buf)png_error(p,"mem");for(int y=0;y<H;y++){png_read_row(p,buf,NULL);sh_row(&s,y,buf,bpp);}}
	*w=s.dw;*h=s.dh;png_destroy_read_struct(&p,&i,NULL);free(buf);sh_free(&s);return true;}
static bool do_webp(const u8*d,size_t n,int mw,int mh,u16*out,int*w,int*h){WebPDecoderConfig c;if(!WebPInitDecoderConfig(&c)||WebPGetFeatures(d,n,&c.input)!=VP8_STATUS_OK)return false;int iw=c.input.width,ih=c.input.height;if(img_crop){int x=CLAMP((int)(img_crop->x*iw),0,iw-1)&~1,y=CLAMP((int)(img_crop->y*ih),0,ih-1)&~1;iw=CLAMP((int)(img_crop->w*iw),1,iw-x);ih=CLAMP((int)(img_crop->h*ih),1,ih-y);c.options.use_cropping=1;c.options.crop_left=x;c.options.crop_top=y;c.options.crop_width=iw;c.options.crop_height=ih;}float k=fminf(1,fminf((float)mw/iw,(float)mh/ih));int W=CLAMP((int)(iw*k),1,mw),H=CLAMP((int)(ih*k),1,mh);
	c.options.use_scaling=1;c.options.scaled_width=W;c.options.scaled_height=H;c.options.no_fancy_upsampling=1;c.output.colorspace=MODE_RGB;bool ok=WebPDecode(d,n,&c)==VP8_STATUS_OK;if(ok)for(int y=0;y<H;y++){const u8*q=c.output.u.RGBA.rgba+y*c.output.u.RGBA.stride;for(int x=0;x<W;x++,q+=3)out[y*mw+x]=(q[0]>>3)<<11|(q[1]>>2)<<5|q[2]>>3;}WebPFreeDecBuffer(&c.output);*w=W;*h=H;return ok;}
bool decode_image(const u8*d,size_t n,int mw,int mh,u16*out,int*w,int*h){if(n>8&&d[0]==0xff&&d[1]==0xd8)return do_jpeg(d,n,mw,mh,out,w,h);if(n>8&&!memcmp(d,"\x89PNG",4))return do_png(d,n,mw,mh,out,w,h);if(n>12&&!memcmp(d+8,"WEBP",4))return do_webp(d,n,mw,mh,out,w,h);return false;}
