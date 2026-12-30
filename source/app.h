// Mii-dia Center for Nintendo 3DS - shared declarations
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
typedef uint8_t u8; 
#ifdef __3DS__
#include <3ds.h>
#else
typedef uint16_t u16; typedef uint32_t u32; typedef int16_t s16; typedef int64_t s64; typedef uint64_t u64;
#endif
#define PI_F 3.14159265f
#define CLAMP(v,a,b) ((v)<(a)?(a):(v)>(b)?(b):(v))
#define DATA_DIR "sdmc:/3ds/MiidiaCenter"
#define OLD_DIR "sdmc:/3ds/MediaDen"          // v1.0.0 kept its files here
#define APP_NAME "Mii-dia Center"
#define VERSION "1.6.0"

// ---- platform (plat_3ds.c / plat_host.c)
const char *plat_path(const char *p);          // maps romfs:/ and sdmc:/ on the PC test build
extern bool plat_is_new;
void *plat_linear(size_t n); void plat_linear_free(void *p);
double plat_time(void);                        // seconds
void plat_flush(void *p, size_t n);
typedef bool (*WorkFn)(void);                   // returns false when there was nothing to do
void plat_worker_start(WorkFn step_media, WorkFn step_pages);   // PC build: called from the main loop
void plat_worker_stop(void);
void *plat_thread(void (*fn)(void)); void plat_join(void *t);     // one more thread, for receiving files
void plat_lock(int which); void plat_unlock(int which);         // 0 media, 1 pages
int plat_battery(void); bool plat_space(u64 *room, u64 *total);   // the SD card, in bytes
bool plat_text(char *buf, int n, const char *hint);   // on-screen keyboard; false when cancelled
void boot_step(const char *what);               // progress while starting: bottom screen and boot.txt
extern bool boot_safe, plat_dead;               // the last start didn't finish; the app stopped on an error
void boot_fail(const char *why);
void plat_clock(int *yday, float *hour);         // the console's own clock, local time
// sound output: 16 bit stereo
bool snd_init(void); void snd_exit(void);
void snd_open(int rate); void snd_close(void); void snd_pause(bool p);
int  snd_space(void);                          // frames that fit now
void snd_write(const s16 *lr, int frames);
double snd_played(void);                       // seconds played since snd_open/snd_flush
void snd_flush(void); void snd_volume(float v);
extern bool snd_ok;

// ---- graphics (gfx_3ds.c / gfx_host.c)
typedef struct { float x, y, z, u, v; u32 c; } Vtx;    // colour is 0xAABBGGRR
typedef struct Tex Tex;
enum { TEX_565, TEX_4444, TEX_A8, TEX_5551 };
enum { G_DEPTH = 1, G_ADD = 2, G_NOWRITE = 4, G_OPAQUE = 8 };   // opaque: the alpha in the picture is ignored
enum { SCR_LEFT, SCR_RIGHT, SCR_BOTTOM };
Tex *tex_new(int w, int h, int fmt);                    // power of two, up to 1024
void tex_free(Tex *t);
void tex_put(Tex *t, const void *px, int w, int h, int stride_px);   // copies rows from the top left
void tex_yuv(Tex *t, const u8 *const p[3], const int st[3], int w, int h);
int tex_w(Tex *t); int tex_h(Tex *t);
void gfx_init(void); void gfx_exit(void);
bool gfx_frame_begin(void); void gfx_frame_end(void);
void gfx_target(int scr, u32 clear);
void gfx_persp(float fovy_deg, float iod);              // iod: signed eye offset for the current screen
void gfx_ortho(void);                                   // pixels, origin at the top left
void gfx_mtx(const float m[12]);                        // model-view, 3x4 row major
void gfx_draw(Tex *t, int flags, const Vtx *v, int n);
void gfx_draw_mix(int id, Tex *a, Tex *b, float k, u32 tint, int flags);   // a stored mesh, a blended toward b, times a colour
int  gfx_static(const Vtx *v, int n); void gfx_draw_static(int id, Tex *t, int flags);
float gfx_slider(void);                                 // 0 when the 3D effect is off
void gfx_rate(int fps); void gfx_load(float *cpu, float *gpu);   // milliseconds for the last frame

#define RGB(r,g,b) (0xff000000u|((u32)(b)<<16)|((u32)(g)<<8)|(u32)(r))
#define HEX(h) RGB(((h)>>16)&255,((h)>>8)&255,(h)&255)
static inline u32 alpha(u32 c, float a) { return (c & 0xffffff) | ((u32)(CLAMP(a,0,1)*(c>>24)) << 24); }
u32 mixc(u32 a, u32 b, float t);

// ---- drawing helpers (draw.c)
typedef struct Font Font;
extern Font *F12, *F16, *F28, *FR[3], *FRH;
extern Tex *T_icons;
void draw_init(void);
void *load_z(const char *path, size_t *n);
void rect(float x, float y, float w, float h, u32 c);
void rrect(float x, float y, float w, float h, float r, u32 c);
void image(Tex *t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, u32 c);
void icon(int id, float x, float y, float size, u32 c);
void circle(float x, float y, float r, u32 c);
void line2(float x0, float y0, float x1, float y1, float w, u32 c);
float text_w(Font *f, const char *s);
float text(Font *f, float x, float y, u32 c, const char *s);                // y is the top of the line
float textf(Font *f, float x, float y, u32 c, const char *fmt, ...);
void text_c(Font *f, float cx, float y, u32 c, const char *s);
void text_fit(Font *f, float x, float y, float w, u32 c, const char *s);    // cut with ...
int  text_wrap(Font *f, const char *s, float w, char out[][128], int max);
int  text_h(Font *f);
int  glyph_adv(Font *f, u32 cp);                                             // 1/16 px
u32  utf8(const char **s);
// text on any plane: origin o, right vector r, down vector d (per pixel)
void text3(Font *f, const float o[3], const float r[3], const float d[3], float z, u32 c, const char *s, int flags);
void quad3(Tex *t, int fl, const float a[3], const float b[3], const float c[3], const float d[3], float u0, float v0, float u1, float v1, u32 col);
void clip_y(float y0, float y1);                                             // 2D clipping for lists; clip_y(0,0) turns it off
void batch_begin(void); void batch_end(void);
enum { IC_SHELF, IC_READ, IC_TV, IC_MUSIC, IC_PLAY, IC_COUNT, IC_PLAYING, IC_PAUSE, IC_REW, IC_FF, IC_PREV, IC_NEXT, IC_TICK, IC_PLUS, IC_MINUS, IC_LOOP, IC_DOT, IC_DISC, IC_UPLOAD, IC_FULL, IC_GEAR, IC_CC, IC_CHANNEL, IC_FILM, IC_PANEL, IC_TRASH, IC_UP, IC_PEN, IC_MENU, IC_BACK, IC_SHUFFLE };

// ---- library (lib.c)
enum { K_BOOK, K_COMIC, K_VIDEO, K_MUSIC, K_MOVIE, K_N };
#define IS_VID(k) ((k)==K_VIDEO||(k)==K_MOVIE)
typedef struct {
	char path[256], title[96]; u8 kind; bool example, done; u32 hash, oldh;   // oldh: before v1.3 a file in a subfolder was known by its name alone
	int pos, total;            // books: character offset / size, comics: page / pages, media: seconds
	u32 color; Tex *cover; float cu, cv; u8 cover_state;   // 0 not loaded, 1 loading, 2 picture, 4 readable but no picture
	u8 readable;                      // 0 not checked, 1 yes, 2 no
	char author[48];
	float lift;
} Item;
extern Item *items; extern int nitems;
extern int kidx[K_N][512], kcount[K_N], kbad[K_N];   // unreadable files are moved to the end of the list
void lib_unreadable(Item *it);
extern struct Save { int books, comics, fsize, examples, vol, hi_stack, hi_worm, loop, sun, subs, subsize, lid, hi_brick, hi_inv, hi_pool, shuffle; int pages; int room, flat, slow, plain, vfull, meter; } save;   // room: -1 not chosen, 0 full 3D, 1 pre-rendered; flat: no 3D effect; slow: 30 frames; plain: no small effects; vfull: films open full screen
void lib_dirs(void); void lib_scan(void); void lib_save(void); void lib_rescan(void);
Item *lib_get(int kind, int i);
extern const char *kind_dir[K_N];
bool ext_is(const char *name, const char *list);
void hue_color(Item *it);
u32 lib_hash(int kind, const char *rel);
Item *lib_find(u32 hash);

// ---- channels (channel.c): named playlists of videos, movies and songs, kept in channels.txt
#define CH_MAX 32
#define CH_ITEMS 200
typedef struct { char name[40]; int n; u32 id[CH_ITEMS]; int nv; short vis[CH_ITEMS]; int cur; } Channel;   // vis: entries whose file is there now
extern Channel *chans; extern int nchans, ch_on;   // ch_on: the channel that is playing, or -1
void ch_load(void); void ch_save(void); void ch_refresh(void);
int ch_new(const char *name); void ch_delete(int c); void ch_rename(int c, const char *name);
bool ch_has(int c, Item *it); bool ch_toggle(int c, Item *it);
Item *ch_item(int c, int row); void ch_remove(int c, int row); void ch_up(int c, int row);
void shuf_from(void); Item *shuf_step(int d, bool wrap, int *row); // the next or previous thing in shuffled order
bool ch_play(int c, int row); bool ch_step(int d);

// ---- subtitles (subs.c)
void subs_open(const char *video); void subs_close(void);
void subs_track(int stream, const char *lang); void subs_packet(int stream, double t, double len, const u8 *d, size_t n);   // text tracks inside the file
const char *subs_at(double t);                     // the lines to show now, or NULL
int subs_count(void); int subs_cur(void); const char *subs_name(void); void subs_next(void);

#define MAXP 40
typedef struct { float x, y, w, h; } Panel;                 // parts of the page, 0..1

// ---- documents (docs.c)
typedef struct Zip Zip;
Zip *zip_open(const char *path); void zip_close(Zip *z);
int zip_count(Zip *z); const char *zip_name(Zip *z, int i); int zip_find(Zip *z, const char *name);
u8 *zip_read(Zip *z, int i, size_t *n, size_t max);
char *doc_text(const char *path, size_t *n);            // UTF-8; lines that begin with \x01 are headings, \x02 is a page break
char *text_file(const char *path, size_t max, size_t *n);   // any encoding in, UTF-8 out
bool doc_ok(const char *path); u8 *epub_cover(const char *path, size_t *n, char *author, size_t an);
bool pdfdoc_cover(const char *path, int mw, int mh, u16 *out, int *w, int *h);
bool pdfdoc_open(const char *path, int *pages); void pdfdoc_close(void);
bool pdfdoc_part(int page, const Panel *p, int maxw, int maxh, u16 *out, int *w, int *h);
bool pdfdoc_page(int page, int maxw, int maxh, u16 *out, int *w, int *h);

// ---- storage (storage.c): your own files, their sizes, and deleting them
void store_open(void); void store_close(void); bool store_tick(int *gone, int *bad);
int store_n(void); bool store_ready(void); bool store_busy(void); u64 store_mine(void); void store_progress(int *done, int *all);
const char *store_row(int i, int *kind, u64 *size, bool *on); void store_mark(int i); void store_none(void); int store_marked(u64 *size); void store_delete(void);
void size_text(char *b, int n, u64 v);

// ---- reader (reader.c)
typedef struct { Tex *tex; int page, w, h, np; Panel pn[MAXP]; } PageTex;
int find_panels(const u16 *px, int w, int h, int stride, Panel *out);   // panels.c
extern struct Reader {
	Item *it; bool is_text; char err[80];
	char *txt; size_t len; int *pg; int npg, cur;       // text pages
	int npages; int panel; Panel view; bool pfull, pclose; float pcx, pcy;   // panel: -1 whole page; view: what panel zoom shows, gliding; pclose: twice as close, moved with the stylus
	float zoom, sx, sy; float flip; int flipdir; bool loading;
} rd;
bool reader_open(Item *it); void reader_close(void);
void reader_go(int page); void reader_relayout(void);
void reader_tick(float dt);
void reader_draw(float x, float y, float w, float h);
void reader_draw_page3(int page, const float o[3], const float r[3], const float d[3], float w, float h, int flags);
PageTex *reader_tex(int page);
Tex *reader_crisp(Panel *area, float *u, float *v);   // the panel decoded again at full sharpness, when it is ready
void panel_step(int d); void panel_at(float x, float y); void panel_off(void); void panel_draw(float w, float h, float a);
bool pages_step(void); void pages_exit(void);
void cover_want(Item *it, bool check_only); void cover_tick(void); void art_set(const u8 *d, size_t n);   // covers are decoded on the worker thread
extern Tex *art_tex; extern float art_u, art_v;
extern Panel *img_crop;   // when set, decode only this part of the picture
bool decode_image(const u8 *d, size_t n, int maxw, int maxh, u16 *out, int *w, int *h);
bool comic_cover(const char *path, int maxw, int maxh, u16 *out, int *w, int *h);
#define RD_W 296
#define RD_H 196

// ---- media (player.c)
extern struct Player {
	Item *it; _Atomic bool open, paused, ended; bool video, audio;
	double dur; int vw, vh; float level[16]; char err[96]; Tex *tex; bool frame; int dropped, shown;
	char artist[64], name[64]; float fx, fxlen; int fxdir; bool fxload;   // the tape winding: seconds left, how long, which way, and whether a film is being loaded
} pl;
bool player_open(Item *it); void player_close(void);
void player_pause(bool p); void player_seek(double t); double player_pos(void);
void player_tick(void); bool player_step(void); void player_next(int d);
bool player_lid(void);                             // keep going with the lid closed?

// ---- room, screens, games, Wi-Fi
extern struct View { float yaw, tyaw, pitch, zoom, tzoom; bool spin; int st; bool full; float full_a; } vw;
void room_init(void); void sun_tick(void); void room_go(int st); void room_tick(float dt, float cx, float cy); void room_draw(int eye); void room_mode(void);
extern int shelf_page, comic_page, sel[K_N];
#define BOOKS_PER_CASE 20
#define COMICS_PER_ROW 7
enum { TAB_SHELF, TAB_READ, TAB_TV, TAB_MUSIC, TAB_PLAY, TAB_COUNT, TAB_N };
extern bool ui_comics; extern int tab; extern float app_t; extern bool want_quit;
enum { B_A=1,B_B=2,B_X=4,B_Y=8,B_L=16,B_R=32,B_UP=64,B_DOWN=128,B_LEFT=256,B_RIGHT=512,B_START=1024,B_SELECT=2048,B_ZL=4096,B_ZR=8192 };
typedef struct { u32 down, held; bool touch, tdown, tup; int tx, ty; float cx, cy; } Input;
void ui_tick(Input *in, float dt); void ui_draw(void); void ui_toast(const char *s);
void ui_tab(int t);
void game_tick(Input *in, float dt, int gy); void game_draw(void); extern const char*const game_names[5]; extern int game_id; extern int game_score; extern int game_state;
void game_snap3(const float o[3], const float r[3], const float d[3]);
typedef struct { char name[96]; volatile long left, total; volatile float rate; int nnext; char next[5][64]; int nlog; char log[5][64]; volatile u64 room; } Incoming;
extern Incoming wi;                                // the file that is coming (bytes, bytes a second), the names after it, and the last ones that arrived
bool wifi_start(void); void wifi_stop(void); bool wifi_busy(void);   // busy: something came in the last seconds
void pool_start(int vs); void pool_tick(Input *in, float dt); void pool_scene(void (*q)(float, float, float, float, u32), bool flat); const char *pool_result(void); const char *pool_why(void);   // vs: 0 easy 3DS, 1 good 3DS, 2 two players
void game_start(int id); void incoming_draw(int eye); bool app_rest(Input *in);   // rest: nothing on the screens needs drawing this time
 extern char wifi_addr[64], wifi_msg[128]; extern int wifi_got; extern bool wifi_on; extern float wifi_part; extern int wifi_wait;   // wifi_part: how much of a file has come, or -1; wifi_wait: files queued after it
void app_init(void); void app_tick(Input *in, float dt); void app_draw(void); void app_exit(void);
