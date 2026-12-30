// PDF pages through MuPDF
#include "app.h"
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
extern fz_document_handler pdf_document_handler;
static fz_context*ctx;static fz_document*doc;
static bool ready(void){if(!ctx){ctx=fz_new_context(NULL,NULL,plat_is_new?16<<20:5<<20);if(!ctx)return false;fz_register_document_handler(ctx,&pdf_document_handler);fz_set_aa_level(ctx,6);}return true;}
bool pdfdoc_open(const char*path,int*pages){
	pdfdoc_close();if(!ready())return false;bool ok=false;fz_try(ctx){doc=fz_open_document(ctx,plat_path(path));if(!fz_needs_password(ctx,doc)){*pages=fz_count_pages(ctx,doc);ok=*pages>0;}}fz_catch(ctx){ok=false;}if(!ok)pdfdoc_close();return ok;}
void pdfdoc_close(void){if(ctx&&doc){fz_drop_document(ctx,doc);doc=NULL;fz_empty_store(ctx);}}
static bool render(fz_document*doc,int n,const Panel*pt,int mw,int mh,u16*out,int*w,int*h){
	fz_page*volatile pg=NULL;fz_pixmap*volatile px=NULL;fz_device*volatile dev=NULL;volatile bool ok=false;
	fz_var(pg);fz_var(px);fz_var(dev);
	fz_try(ctx){pg=fz_load_page(ctx,doc,n);fz_rect b=fz_bound_page(ctx,pg);if(pt){float w=b.x1-b.x0,h=b.y1-b.y0;b.x0+=pt->x*w;b.y0+=pt->y*h;b.x1=b.x0+pt->w*w;b.y1=b.y0+pt->h*h;}float s=fz_min(mw/(b.x1-b.x0),mh/(b.y1-b.y0));fz_matrix m=fz_pre_scale(fz_translate(0,0),s,s);b=fz_transform_rect(b,m);fz_irect r=fz_round_rect(b);if(r.x1-r.x0>mw)r.x1=r.x0+mw;if(r.y1-r.y0>mh)r.y1=r.y0+mh;
		px=fz_new_pixmap_with_bbox(ctx,fz_device_rgb(ctx),r,NULL,0);fz_clear_pixmap_with_value(ctx,px,255);dev=fz_new_draw_device(ctx,m,px);fz_run_page(ctx,pg,dev,fz_identity,NULL);fz_close_device(ctx,dev);
		int W=px->w,H=px->h;for(int y=0;y<H;y++){const u8*q=px->samples+y*px->stride;for(int x=0;x<W;x++,q+=3)out[y*mw+x]=(q[0]>>3)<<11|(q[1]>>2)<<5|q[2]>>3;}*w=W;*h=H;ok=true;}
	fz_always(ctx){fz_drop_device(ctx,dev);fz_drop_pixmap(ctx,px);fz_drop_page(ctx,pg);}fz_catch(ctx){ok=false;}
	return ok;}
bool pdfdoc_page(int n,int mw,int mh,u16*out,int*w,int*h){return doc&&render(doc,n,NULL,mw,mh,out,w,h);}
bool pdfdoc_part(int n,const Panel*p,int mw,int mh,u16*out,int*w,int*h){return doc&&render(doc,n,p,mw,mh,out,w,h);}
bool pdfdoc_cover(const char*path,int mw,int mh,u16*out,int*w,int*h){
	if(!ready())return false;fz_document*volatile d=NULL;volatile bool ok=false;fz_var(d);fz_try(ctx){d=fz_open_document(ctx,plat_path(path));ok=!fz_needs_password(ctx,d)&&fz_count_pages(ctx,d)>0;}fz_catch(ctx){ok=false;}
	if(ok)ok=render(d,0,NULL,mw,mh,out,w,h);if(d)fz_drop_document(ctx,d);if(!doc)fz_empty_store(ctx);return ok;}
