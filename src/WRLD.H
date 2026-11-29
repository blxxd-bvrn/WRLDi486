/*
 * WRLD.H - WRLDi486 shell: core API shared by every module.
 * Turbo C 2.01, large memory model, VGA 640x480x16.
 */
#ifndef WRLD_H
#define WRLD_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include <alloc.h>
#include <mem.h>

#define WRLD_VERSION "1.0"
#define SCR_W 640
#define SCR_H 480

typedef unsigned char BYTE;
typedef unsigned int  WORD;

typedef struct { int l, t, r, b; } RECT;      /* right/bottom exclusive */

/* ---------------------------------------------------------------- colours */
#define C_BLACK   0
#define C_NAVY    1
#define C_GREEN   2
#define C_TEAL    3
#define C_MAROON  4
#define C_PURPLE  5
#define C_OLIVE   6
#define C_SILVER  7
#define C_GRAY    8
#define C_BLUE    9
#define C_LIME    10
#define C_CYAN    11
#define C_RED     12
#define C_MAGENTA 13
#define C_YELLOW  14
#define C_WHITE   15
#define C_NONE    255                         /* transparent pixel */

/* system colour slots (Control Panel > Color) */
#define SC_DESKTOP            0
#define SC_APPWORKSPACE       1
#define SC_WINDOW             2
#define SC_WINDOWTEXT         3
#define SC_MENU               4
#define SC_MENUTEXT           5
#define SC_ACTIVECAPTION      6
#define SC_INACTIVECAPTION    7
#define SC_CAPTIONTEXT        8
#define SC_INACTIVECAPTIONTEXT 9
#define SC_ACTIVEBORDER       10
#define SC_INACTIVEBORDER     11
#define SC_WINDOWFRAME        12
#define SC_SCROLLBAR          13
#define SC_BTNFACE            14
#define SC_BTNSHADOW          15
#define SC_BTNTEXT            16
#define SC_GRAYTEXT           17
#define SC_HIGHLIGHT          18
#define SC_HIGHLIGHTTEXT      19
#define SC_BTNHIGHLIGHT       20
#define SC_COUNT              21
extern BYTE syscol[SC_COUNT];
#define SYSC(i) (syscol[i])

/* ---------------------------------------------------------------- utils */
void r_set(RECT *r, int l, int t, int w, int h);
int  r_inter(RECT *d, const RECT *a, const RECT *b);   /* returns 0 if empty */
void r_union(RECT *d, const RECT *a, const RECT *b);
int  r_in(const RECT *r, int x, int y);
int  r_empty(const RECT *r);
void r_off(RECT *r, int dx, int dy);
int  r_contains(const RECT *outer, const RECT *inner);
long tick_ms(void);                 /* milliseconds since midnight (55 ms steps) */
char *str_ncpy(char *d, const char *s, int n);  /* always terminates */
int  str_icmp(const char *a, const char *b);
void str_upper(char *s);
void path_join(char *out, const char *dir, const char *name);
const char *path_file(const char *p);
void path_ext(char *out, const char *p);       /* "TXT" */
void wlog(const char *fmt, ...);               /* debug log to C:\WRLD\WRLD.LOG */
extern char g_home[80];             /* C:\WRLD */

/* ---------------------------------------------------------------- images */
typedef struct {
    int w, h;
    int packed;                     /* 0: 1 byte/pixel (255=transparent) 1: 4bpp */
    int trans;                      /* contains transparent pixels */
    int rpc;                        /* rows per allocation chunk */
    int ems;                        /* pixel rows live in the EMS page frame */
    BYTE far * far *row;
} IMAGE;
IMAGE *img_new(int w, int h, int packed, int fill);
IMAGE *img_load(const char *path);  /* BMP 1/4/8/24 bpp, mapped to the VGA palette */
IMAGE *img_copy(IMAGE *src, int x, int y, int w, int h);
int    img_save(IMAGE *im, const char *path);     /* 4bpp Windows BMP */
void   img_free(IMAGE *im);
int    img_get(IMAGE *im, int x, int y);
void   img_set(IMAGE *im, int x, int y, int c);
IMAGE *icon_get(const char *name);  /* cached load of C:\WRLD\ICONS\<name>.BMP */
int    ems_init(void);              /* map 64 KB of expanded memory for bitmaps */
void   ems_done(void);
extern int img_alloc_ems;           /* 0 conventional, 1 EMS icon arena, 2 EMS wallpaper slot */
IMAGE *sysbmp(const char *name);    /* cached load of C:\WRLD\SYSTEM\<name>.BMP */

typedef struct {                    /* streaming BMP reader */
    FILE *f;
    int w, h, bpp, topdown, stride;
    BYTE pal[256][3];
    int ncol;
    long dataofs;
} BMPREAD;
int  bmp_open(BMPREAD *b, const char *path);
int  bmp_row(BMPREAD *b, int y, BYTE *out);    /* raw indices (or RGB for 24bpp) of row y (top=0) */
void bmp_close(BMPREAD *b);
int  pal_nearest(int r, int g, int b);
extern BYTE winpal[16][3];

/* ---------------------------------------------------------------- graphics */
extern int  g_ox, g_oy;             /* drawing origin (screen coords) */
extern RECT g_clip;                 /* clip rect in screen coords */
extern IMAGE *g_tgt;                /* NULL = screen */
typedef struct { int ox, oy; RECT clip; IMAGE *tgt; } GSTATE;
void g_save(GSTATE *s);
void g_restore(GSTATE *s);
void g_target(IMAGE *im);           /* draw into image (origin 0, clip = image) */
void g_cliprel(int x, int y, int w, int h);    /* intersect clip with origin-relative rect */
int  g_visible(int x, int y, int w, int h);    /* any part inside the clip? */

int  g_init(void);
void g_done(void);
void g_setpal16(BYTE pal[16][3]);
void g_setdac(int i, int r, int g, int b);     /* 0..255 8-bit */
void g_fadepal(BYTE from[16][3], BYTE to[16][3], int steps, int ms);
void g_compose(RECT *r, void (*paint)(RECT *band), void (*overlay)(RECT *band));
extern int g_readback;              /* compose starts from the current VGA contents */
void g_vga_row(int y, BYTE *idx, int x0, int n); /* write raw indices straight to VGA */
void g_vga_clear(int c);
int  g_screenshot(const char *path);

void g_pixel(int x, int y, int c);
int  g_getpixel(int x, int y);
void g_hline(int x, int y, int w, int c);
void g_vline(int x, int y, int h, int c);
void g_fill(int x, int y, int w, int h, int c);
void g_rect(int x, int y, int w, int h, int c);
void g_line(int x0, int y0, int x1, int y1, int c);
void g_thickline(int x0, int y0, int x1, int y1, int c, int t);
void g_ellipse(int x, int y, int w, int h, int c, int filled);
void g_pattern(int x, int y, int w, int h, const BYTE *pat8, int fg, int bg);
void g_dither(int x, int y, int w, int h, int c1, int c2);   /* 50% checker */
void g_invert(int x, int y, int w, int h);                   /* xor 15 */
void g_xorframe(int x, int y, int w, int h, int t);          /* dotted xor frame */
void g_focusrect(int x, int y, int w, int h);                /* dotted focus rect */
void g_bevel(int x, int y, int w, int h, int raised, int depth);
void g_button(int x, int y, int w, int h, int pressed);      /* face + bevel */
void g_image(IMAGE *im, int x, int y);
void g_imagepart(IMAGE *im, int sx, int sy, int w, int h, int dx, int dy);
void g_imagescaled(IMAGE *im, int x, int y, int w, int h);
void g_imagegray(IMAGE *im, int x, int y);                   /* disabled look */
void g_bits(int x, int y, unsigned bits, int n, int c);      /* n<=16, msb first */
void g_rowpix(int x, int y, BYTE far *src, int n);           /* 1 byte/pixel row */
void g_polygon(int n, int *xy, int c, int filled);
void g_floodfill(int x, int y, int c);                       /* image targets only */

/* generic shape plotters (used by Paint to draw into images) */
void shape_line(int x0, int y0, int x1, int y1, void (*plot)(int, int));
void shape_ellipse(int x, int y, int w, int h, void (*plot)(int, int), void (*span)(int, int, int));

/* ---------------------------------------------------------------- fonts */
#define FNT_SYSTEM   0              /* proportional 16 px (System) */
#define FNT_FIXED    1              /* Fixedsys 8x16 */
#define FNT_TERMINAL 2              /* Terminal 8x14 */
#define FNT_SANS     3              /* proportional 14 px (Helv) */
#define FNT_SMALL    4              /* 8x8 */
#define FNT_TRIPLEX  5              /* stroked, scalable */
#define FNT_SANSSERIF 6
#define FNT_GOTHIC   7
#define FNT_SCRIPT   8              /* small stroked font (LITT.CHR) */
#define FNT_COUNT    9
#define FS_BOLD      0x20
#define FS_ULINE     0x40
#define FS_ITALIC    0x80
#define FONT(id, size, style) ((id) | (style) | ((size) << 8))
extern const char *font_names[FNT_COUNT];
int  font_init(void);
int  t_height(int font);
int  t_ascent(int font);
int  t_charw(int font, int ch);
int  t_width(int font, const char *s);
int  t_widthn(int font, const char *s, int n);
int  t_width_amp(int font, const char *s);              /* ignores '&' */
void g_text(int x, int y, const char *s, int font, int c);
void g_textn(int x, int y, const char *s, int n, int font, int c);
void g_char(int x, int y, int ch, int font, int c);
void g_text_amp(int x, int y, const char *s, int font, int c);  /* &X underlines X */
void g_textc(int x, int y, int w, const char *s, int font, int c); /* centered */
int  g_textwrap(int x, int y, int w, const char *s, int font, int c, int draw); /* returns height */
int  font_isfixed(int font);
int  font_stroked(int font);

/* ---------------------------------------------------------------- input */
#define K_BS     8
#define K_TAB    9
#define K_ENTER  13
#define K_ESC    27
#define K_EXT    0x100
#define K_F1     0x13B
#define K_F2     0x13C
#define K_F3     0x13D
#define K_F4     0x13E
#define K_F5     0x13F
#define K_F6     0x140
#define K_F7     0x141
#define K_F8     0x142
#define K_F9     0x143
#define K_F10    0x144
#define K_F11    0x185
#define K_F12    0x186
#define K_HOME   0x147
#define K_UP     0x148
#define K_PGUP   0x149
#define K_LEFT   0x14B
#define K_RIGHT  0x14D
#define K_END    0x14F
#define K_DOWN   0x150
#define K_PGDN   0x151
#define K_INS    0x152
#define K_DEL    0x153
#define K_STAB   0x10F              /* shift+tab */
#define K_CLEFT  0x173
#define K_CRIGHT 0x174
#define K_CEND   0x175
#define K_CHOME  0x177
#define K_CPGUP  0x184
#define K_CPGDN  0x176
#define K_ALTF4  0x16B
#define K_CF4    0x161
#define K_CF6    0x163
#define K_ALTESC 0x101
#define K_ALTSPC 0x1FF              /* synthesised */
#define K_ALTTAB 0x1FE              /* synthesised */
#define K_ALTMINUS 0x182
#define K_CTRLESC 0x1FD             /* synthesised */
#define KS_SHIFT 3
#define KS_CTRL  4
#define KS_ALT   8
int key_altletter(int key);         /* letter for Alt+letter or 0 */

#define EV_NONE   0
#define EV_MOVE   1
#define EV_LDOWN  2
#define EV_LUP    3
#define EV_RDOWN  4
#define EV_RUP    5
#define EV_KEY    6
#define EV_LDBL   7
#define EV_ALTUP  8                 /* Alt pressed and released alone */
typedef struct { int type, x, y, key, shift; } EVENT;
extern int ms_x, ms_y, ms_b, kb_shift;
int  in_init(void);
void in_done(void);
int  in_poll(EVENT *e);
void in_warp(int x, int y);
void in_setspeed(int s);
extern int in_swap, in_dblms, in_scripting;
int  script_load(const char *path);

/* ---------------------------------------------------------------- windows */
typedef struct WINDOW WINDOW;
typedef struct CONTROL CONTROL;
typedef long (*WNDPROC)(WINDOW *w, int msg, int a, long b);

typedef struct MENUITEM {
    const char *text;               /* "&Open...\tCtrl+O", "-" separator, NULL ends */
    int id;
    int flags;
    struct MENUITEM *sub;
} MENUITEM;
#define MF_CHECKED 1
#define MF_GRAYED  2
#define MF_BREAK   4
#define MF_RADIO   8

typedef struct { int min, max, pos, page; } SCROLL;

#define WS_CAPTION  0x0001
#define WS_SYSMENU  0x0002
#define WS_MINBOX   0x0004
#define WS_MAXBOX   0x0008
#define WS_THICK    0x0010
#define WS_DLGFRAME 0x0020
#define WS_VSCROLL  0x0040
#define WS_HSCROLL  0x0080
#define WS_IDLE     0x0100          /* wants WM_IDLE every pump */
#define WS_MDICHILD 0x0200
#define WS_MDIPARENT 0x0400
#define WS_POPUP    0x0800
#define WS_BORDER   0x1000
#define WS_DIALOG   0x2000          /* dialog keyboard navigation */
#define WS_NOMINICON 0x4000
#define WS_BGIDLE   0x8000          /* WM_IDLE even while minimised (music playback) */
#define WS_OVERLAPPED (WS_CAPTION|WS_SYSMENU|WS_MINBOX|WS_MAXBOX|WS_THICK)
#define WS_DLGSTD   (WS_CAPTION|WS_SYSMENU|WS_DLGFRAME|WS_DIALOG)
#define WS_FIXEDWIN (WS_CAPTION|WS_SYSMENU|WS_MINBOX|WS_BORDER)

#define WST_NORMAL 0
#define WST_MIN    1
#define WST_MAX    2

#define CW_DEFAULT (-32000)
#define BG_NONE   (-1)
#define BG_WINDOW (-2)
#define BG_FACE   (-3)
#define BG_WORK   (-4)

struct WINDOW {
    WINDOW *parent, *prev, *next, *first, *last;   /* z-order: first = bottom */
    RECT r, rnorm;
    char title[80];
    unsigned style;
    int state, prevstate;
    WNDPROC proc;
    void *data;
    MENUITEM *menu;
    IMAGE *icon;
    char app[9];
    WINDOW *owner;
    int disabled;
    int result;
    int dead, busy, hold;
    CONTROL *ctl, *focus;
    int minw, minh;
    int iconx, icony, iconset;
    SCROLL vs, hs;
    long tperiod, tnext;
    int cursor;
    int caretx, carety, careth, caretvis;
    int bg;                         /* client erase colour: -1 none, BG_* or colour */
    int modal;                      /* is a modal dialog (owner disabled) */
    WINDOW *mdiact;                 /* active MDI child */
    int id;
    long user;
};

#define WM_CREATE     1
#define WM_DESTROY    2
#define WM_PAINT      3
#define WM_SIZE       4
#define WM_CLOSE      5
#define WM_LBUTTONDOWN 6
#define WM_LBUTTONUP  7
#define WM_MOUSEMOVE  8
#define WM_LBUTTONDBLCLK 9
#define WM_RBUTTONDOWN 10
#define WM_RBUTTONUP  11
#define WM_KEY        12            /* a = key code, b = shift state */
#define WM_TIMER      13
#define WM_COMMAND    14            /* a = id, b = notification */
#define WM_IDLE       15
#define WM_ACTIVATE   16            /* a = 1 active / 0 inactive */
#define WM_INITMENU   17            /* a = popup index, b = (long)(MENUITEM*) */
#define WM_VSCROLL    18            /* a = SB_ code, b = thumb pos */
#define WM_HSCROLL    19
#define WM_PAINTICON  20            /* paint minimised icon at (0,0) 32x32 */
#define WM_MOVE       21
#define WM_QUERYEND   22            /* return 0 to refuse (unsaved docs) */
#define WM_SAVESTATE  23            /* b = (long)(char*) 128-byte buffer */
#define WM_SETTINGS   24            /* colours / settings changed */
#define WM_MDIACTIVATE 25
#define WM_MOUSELEAVE 26

#define SB_LINEUP     0
#define SB_LINEDOWN   1
#define SB_PAGEUP     2
#define SB_PAGEDOWN   3
#define SB_THUMBTRACK 4
#define SB_THUMBPOS   5
#define SB_TOP        6
#define SB_BOTTOM     7
#define SB_ENDSCROLL  8

#define CUR_ARROW  0
#define CUR_WAIT   1
#define CUR_IBEAM  2
#define CUR_CROSS  3
#define CUR_SIZENS 4
#define CUR_SIZEWE 5
#define CUR_SIZENWSE 6
#define CUR_SIZENESW 7
#define CUR_MOVE   8
#define CUR_HAND   9
#define CUR_NO     10
#define CUR_COUNT  11

/* metrics */
#define M_FRAME    4
#define M_DLGFRAME 5
#define M_CAPTION  19               /* caption height including the line under it */
#define M_MENU     19               /* menu bar height including the line under it */
#define M_SCROLL   17
#define M_ICONW    76
#define M_ICONH    64

extern WINDOW *desk, *active;
int wm_init(void);
extern int wm_quit;
extern int wm_pumpdepth;

WINDOW *wm_create(const char *title, int x, int y, int w, int h,
                  unsigned style, WNDPROC proc, void *data, WINDOW *parent);
void wm_destroy(WINDOW *w);
long wm_defproc(WINDOW *w, int msg, int a, long b);
long wm_send(WINDOW *w, int msg, int a, long b);
void wm_activate(WINDOW *w);
void wm_settitle(WINDOW *w, const char *t);
void wm_setrect(WINDOW *w, int x, int y, int ww, int hh);
void wm_minimize(WINDOW *w);
void wm_maximize(WINDOW *w);
void wm_restore(WINDOW *w);
void wm_client(WINDOW *w, RECT *out);          /* client rect, screen coords */
int  wm_cw(WINDOW *w);
int  wm_ch(WINDOW *w);
void wm_sizeclient(WINDOW *w, int cw, int ch); /* resize so client becomes cw x ch */
void wm_invalidate(WINDOW *w);                 /* whole window */
void wm_invalrect(WINDOW *w, int x, int y, int ww, int hh); /* client coords */
void wm_dirty(RECT *r);                        /* screen rect */
void wm_settimer(WINDOW *w, long ms);
void wm_setcaret(WINDOW *w, int x, int y, int h);
void wm_hidecaret(WINDOW *w);
void wm_capture(WINDOW *w);
void wm_setscroll(WINDOW *w, int vert, int min, int max, int pos, int page);
int  sb_newpos(SCROLL *s, int code, long thumb);
void wm_pump(void);
int  wm_pump_ev(EVENT *e);
void wm_busy(int on);
void wm_setcursor(int c);                      /* forced cursor, -1 = auto */
int  wm_isvalid(WINDOW *w);
int  wm_unobscured(WINDOW *w);
int  wm_direct(WINDOW *w, RECT *crect, void (*fn)(WINDOW *, void *), void *ctx);
void wm_beep(void);
void wm_tile(WINDOW *parent, int vert);
void wm_cascade(WINDOW *parent);
void wm_arrange_icons(WINDOW *parent);
WINDOW *wm_find_app(const char *app);
void wm_overlay(RECT *r, void (*paint)(void *), void *ctx);  /* popup layer (r=NULL removes) */
void wm_paint_win_icon(WINDOW *w, int x, int y);
void wm_toplevel_list(WINDOW **list, int *n, int max);
void wm_repaint_all(void);
void wm_hide_cursor(int hide);
int  wm_nc_menu(WINDOW *w, RECT *bar);         /* menu bar rect (screen); 0 if none */
extern int cfg_sound, cfg_blink, cfg_icon_spacing, cfg_saver, cfg_saver_min;

/* menus */
int  menu_track(WINDOW *w, MENUITEM *bar, int open, int x, int y, int keyboard);
int  menu_popup(WINDOW *w, MENUITEM *items, int x, int y);
void menu_paintbar(WINDOW *w, RECT *bar, int sel);
int  menu_barhit(WINDOW *w, RECT *bar, int x);
int  menu_mnemonic(MENUITEM *items, int ch);
int  menu_barsel(WINDOW *w);
int  menu_active(void);
void menu_check(MENUITEM *m, int id, int on);
void menu_gray(MENUITEM *m, int id, int on);
int  sysmenu(WINDOW *w, int x, int y);

/* ---------------------------------------------------------------- controls */
#define CT_BUTTON 0
#define CT_CHECK  1
#define CT_RADIO  2
#define CT_LABEL  3
#define CT_EDIT   4
#define CT_LIST   5
#define CT_COMBO  6
#define CT_GROUP  7
#define CT_HSCROLL 8
#define CT_VSCROLL 9
#define CT_ICON   10
#define CT_FRAME  11                /* sunken / plain frame (decoration) */
#define CT_USER   12                /* app paints it in WM_PAINT; clicks -> WM_COMMAND */

#define CF_DISABLED 0x0001
#define CF_HIDDEN   0x0002
#define CF_DEFAULT  0x0004
#define CF_CENTER   0x0008
#define CF_RIGHT    0x0010
#define CF_SORT     0x0020
#define CF_READONLY 0x0040
#define CF_PASSWORD 0x0080
#define CF_NOFOCUS  0x0100
#define CF_BOLD     0x0200
#define CF_ICONS    0x0400          /* list items carry icons */
#define CF_GROUPSTART 0x0800
#define CF_WRAP     0x1000

#define CN_CLICKED   0
#define CN_CHANGE    1
#define CN_SELCHANGE 2
#define CN_DBLCLK    3
#define CN_FOCUS     4

#define IDOK     1
#define IDCANCEL 2
#define IDABORT  3
#define IDRETRY  4
#define IDIGNORE 5
#define IDYES    6
#define IDNO     7

typedef struct { char *text; IMAGE *icon; int indent; long data; } LITEM;

struct CONTROL {
    CONTROL *next;
    WINDOW *win;
    int type, id;
    RECT r;                         /* client coords */
    char *text;
    int textmax;
    int value;
    int flags;
    int font;
    int caret, sel, scroll;
    LITEM *items;
    int nitems, cap, top;
    SCROLL sb;
    int pressed;
    IMAGE *img;
    long data;
};

CONTROL *ctl_add(WINDOW *w, int type, int id, int x, int y, int ww, int hh, const char *text, int flags);
CONTROL *ctl_find(WINDOW *w, int id);
void ctl_settext(WINDOW *w, int id, const char *t);
char *ctl_gettext(WINDOW *w, int id);
void ctl_setvalue(WINDOW *w, int id, int v);
int  ctl_getvalue(WINDOW *w, int id);
void ctl_enable(WINDOW *w, int id, int on);
void ctl_show(WINDOW *w, int id, int on);
void ctl_focus(WINDOW *w, CONTROL *c);
void ctl_invalidate(CONTROL *c);
void ctl_freeall(WINDOW *w);
void ctl_paintall(WINDOW *w);
int  ctl_mouse(WINDOW *w, int msg, int x, int y);   /* 1 = handled */
int  ctl_key(WINDOW *w, int key, int shift);        /* 1 = handled */
int  list_add(WINDOW *w, int id, const char *text, IMAGE *icon, long data);
void list_clear(WINDOW *w, int id);
int  list_count(WINDOW *w, int id);
const char *list_text(WINDOW *w, int id, int i);
long list_data(WINDOW *w, int id, int i);
void list_setsel(WINDOW *w, int id, int i);
int  list_find(WINDOW *w, int id, const char *text);
void sb_paint(int x, int y, int len, int vert, SCROLL *s, int pressed);
int  sb_hit(int len, int vert, SCROLL *s, int pos);
int  sb_track(WINDOW *w, int x, int y, int len, int vert, SCROLL *s, int part, CONTROL *c);
void draw_check(int x, int y, int on, int disabled);
void draw_radio(int x, int y, int on, int disabled);
void draw_arrow(int x, int y, int dir, int c);     /* dir 0 up 1 down 2 left 3 right */

/* ---------------------------------------------------------------- dialogs */
#define MB_OK          0
#define MB_OKCANCEL    1
#define MB_YESNO       2
#define MB_YESNOCANCEL 3
#define MB_RETRYCANCEL 4
#define MB_ICONSTOP    0x10
#define MB_ICONQUESTION 0x20
#define MB_ICONEXCLAM  0x30
#define MB_ICONINFO    0x40

WINDOW *dlg_create(WINDOW *owner, const char *title, int cw, int ch, WNDPROC proc, void *data);
int  dlg_run(WINDOW *dlg);
void dlg_end(WINDOW *dlg, int result);
long dlg_defproc(WINDOW *w, int msg, int a, long b);
int  msgbox(WINDOW *owner, const char *text, const char *title, int flags);
int  inputbox(WINDOW *owner, const char *title, const char *prompt, char *buf, int max);
int  filedlg(WINDOW *owner, const char *title, char *path, const char *filters, int save);
void aboutbox(WINDOW *owner, const char *app, const char *extra, IMAGE *icon);
int  fontdlg(WINDOW *owner, int *font);
int  colordlg(WINDOW *owner, int *color);

/* ---------------------------------------------------------------- clipboard */
void clip_settext(const char far *s, unsigned n);
char far *clip_gettext(unsigned *n);
void clip_setimage(IMAGE *im);
IMAGE *clip_getimage(void);

/* ---------------------------------------------------------------- ini */
typedef struct { char path[80]; char **line; int n, cap, dirty; } INI;
INI  *ini_open(const char *path);
void  ini_close(INI *ini);          /* saves when dirty */
void  ini_save(INI *ini);
const char *ini_get(INI *ini, const char *sec, const char *key, const char *def);
int   ini_getint(INI *ini, const char *sec, const char *key, int def);
void  ini_set(INI *ini, const char *sec, const char *key, const char *val);
void  ini_setint(INI *ini, const char *sec, const char *key, int v);
void  ini_delsec(INI *ini, const char *sec);
void  ini_delkey(INI *ini, const char *sec, const char *key);
int   ini_keys(INI *ini, const char *sec, char **keys, int max);
extern INI *cfg;                    /* C:\WRLD\WRLD.INI */

/* ---------------------------------------------------------------- shell */
typedef WINDOW *(*APPMAIN)(const char *args);
typedef struct { const char *exe; const char *title; const char *icon; APPMAIN run; int single; } APPDEF;
extern APPDEF apps[];
APPDEF *app_find(const char *exe);
WINDOW *app_run(const char *cmd, const char *dir);   /* internal app or DOS program */
int  run_dos(const char *cmd, const char *dir);
void shell_exit(int ask);
void taskman(void);
void apply_settings(void);
void desk_load(void);
void desk_paint(RECT *band);
void saver_run(void);
int  file_isapp(const char *path, char *appname);
int  open_document(const char *path);
extern int shell_restarting;

/* applications */
WINDOW *progman_main(const char *args);
WINDOW *notepad_main(const char *args);
WINDOW *paint_main(const char *args);
WINDOW *charmap_main(const char *args);
WINDOW *control_main(const char *args);
WINDOW *clock_main(const char *args);
WINDOW *calendar_main(const char *args);
WINDOW *winfile_main(const char *args);
WINDOW *sol_main(const char *args);
WINDOW *mine_main(const char *args);
WINDOW *reversi_main(const char *args);
WINDOW *hangman_main(const char *args);
WINDOW *sysinfo_main(const char *args);
WINDOW *progman_window(void);
WINDOW *music_main(const char *args);
WINDOW *sndrec_main(const char *args);
WINDOW *mplayer_main(const char *args);
void mplayer_release(void);
void snd_done(void);
int  wav_play(const char *path);   /* 1 = Sound Blaster, 2 = PC speaker, 0 = failed */
void wav_poll(void);
void wav_stop(void);
int  wav_playing(void);
void startup_sound(void);

/* digital audio (AUDIO.C) */
typedef struct { unsigned rate; int bits, chans; long dataofs, datalen, frames; } WAVINFO;
int  wav_info(FILE *f, WAVINFO *w);
void wav_header(FILE *f, unsigned rate, long datalen);   /* 8-bit mono */
int  wav_read8(FILE *f, WAVINFO *w, int step, BYTE far *out, BYTE far *tmp, unsigned n, long *left);
extern int au_sbok;
extern unsigned au_dspver;
int  au_detect(void);
int  au_play_file(const char *path, long startsample);   /* 1 SB, 2 PC speaker, 0 failed */
int  au_record_file(const char *path, unsigned rate);   /* Sound Blaster only */
void au_stop(void);
void au_poll(void);
int  au_state(void);                /* 0 idle, 1 playing, 2 recording */
int  au_pwm(void);
long au_pos(void);
long au_len(void);
unsigned au_rate(void);
int  au_level(void);
int  snd_active(void);
void snd_shutdown(void);

#endif
