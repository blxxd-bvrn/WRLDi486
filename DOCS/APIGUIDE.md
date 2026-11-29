# WRLDi486 application developer guide

WRLDi486 is a Windows 3.1 look-alike GUI shell for DOS written in **Turbo C 2.01**
(16-bit real mode, large memory model, VGA 640x480x16). All "Windows apps" are
modules compiled into one executable `WRLD.EXE` and run cooperatively inside the
window manager. The full API is in `SRC\WRLD.H` - read it first.

## Build / test
* Build: `powershell -ExecutionPolicy Bypass -File D:\TheWRLDi486\WRLDi486\tools\build.ps1 -Target wrld`
  (compiles stale `SRC\*.C` with TCC inside headless DOSBox-X, links `DISK\WRLD\WRLD.EXE`).
  Any `.H` change rebuilds everything. Builds and test runs from several agents are
  serialized by a mutex, so waiting a bit is normal.
  If an *other* file fails to compile, the link may fail - that is not your problem;
  wait and retry, never edit other people's files.
* Test headless with an automation script (C: = `DISK`):
  write `DISK\WRLD\TEST\<NAME>.SCR`, then run
  `powershell -ExecutionPolicy Bypass -File D:\TheWRLDi486\WRLDi486\tools\test.ps1 -Cmd "CD \WRLD|WRLD.EXE /NOBOOT /SCRIPT=C:\WRLD\TEST\<NAME>.SCR"`
  Screenshots (`shot NAME`) appear as `BUILD\SHOTS\name.png` (lower case) - look at them with the read tool.
  Script commands (one per line, `#` comments):
  `run NOTEPAD C:\WRLD\README.TXT` (launch app), `move x y`, `down`, `up`, `click x y`,
  `dclick x y`, `rclick x y`, `drag x0 y0 x1 y1`, `key enter|esc|tab|stab|bs|space|up|down|left|right|home|end|pgup|pgdn|del|ins|f1..f12|altf4|alt+f|ctrl+c|shift+right`,
  `type some text`, `wait ms`, `shot NAME` (max 8 chars), `log text` (writes to `DISK\WRLD\WRLD.LOG` with free memory), `quit`.
  Coordinates are screen pixels. The App Manager window opens first at startup; your app window opens on top of it when you `run` it.
  Debug output: `wlog("fmt", ...)` appends to `DISK\WRLD\WRLD.LOG` (printed by test.ps1).

## Turbo C 2.01 rules (important)
* C89: no `//` comments, declarations only at the top of a block, no `inline`, no `bool`.
* `int` is 16 bit. Use `long` for values > 32767 (e.g. `(long)a * b`). `sizeof(void*) == 4`.
* All static data of ALL modules shares one 64 KB segment (DGROUP), including string
  literals. Keep big tables out of static data: allocate with `malloc`/`farmalloc` or load
  from files in `DISK\WRLD\DATA\` (path: `path_join(buf, g_home, "DATA\\FILE.TXT")`).
  Keep your static data well under ~4 KB per module.
* Each module's code must stay below 64 KB (roughly 2500 lines). Split into two files if needed.
* No inline assembler. Floating point works (emulated or 487) but is slow: avoid in loops.
* 8.3 upper-case file names. Source files must be `SRC\*.C`; the build converts LF to CRLF itself.
* Free conventional memory is limited (~350 KB heap for everything). Allocate per window
  instance, free in `WM_DESTROY`, and check allocation results.

## Application structure
Each app exposes `WINDOW *xxx_main(const char *args)` (already declared in WRLD.H and
registered in MAIN.C's `apps[]` table). It allocates its instance state, creates the
window and returns it (or NULL on failure).

```c
typedef struct { int count; } MYDATA;
static MENUITEM m_file[] = { {"&New", 101, 0, NULL}, {"-", 0, 0, NULL}, {"E&xit", 102, 0, NULL}, {NULL, 0, 0, NULL} };
static MENUITEM m_bar[]  = { {"&File", 0, 0, m_file}, {"&Help", 0, 0, m_help}, {NULL, 0, 0, NULL} };

static long proc(WINDOW *w, int msg, int a, long b)
{
    MYDATA *d = (MYDATA *)w->data;
    switch (msg) {
    case WM_CREATE: w->menu = m_bar; w->icon = icon_get("NOTEPAD"); return 0;
    case WM_PAINT:  g_text(4, 4, "Hello", FNT_SYSTEM, SYSC(SC_WINDOWTEXT)); return 1;
    case WM_LBUTTONDOWN: /* a = x, b = y (client coords) */ d->count++; wm_invalidate(w); return 1;
    case WM_KEY: /* a = key code (see K_*), b = shift state KS_* */ return 0;
    case WM_COMMAND: if (a == 102) wm_send(w, WM_CLOSE, 0, 0); return 1;
    case WM_DESTROY: free(d); w->data = NULL; return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *my_main(const char *args)
{
    MYDATA *d = (MYDATA *)calloc(1, sizeof(MYDATA));
    WINDOW *w;
    if (!d) { msgbox(active, "Not enough memory.", "My App", MB_OK | MB_ICONSTOP); return NULL; }
    w = wm_create("My App", CW_DEFAULT, CW_DEFAULT, 400, 300, WS_OVERLAPPED, proc, d, NULL);
    if (!w) free(d);
    return w;
}
```

### Window manager facts
* Coordinates in all client messages and drawing calls are **client-relative**.
  `wm_cw(w)`, `wm_ch(w)` give the client size; `wm_sizeclient(w, cw, ch)` resizes the
  window so the client gets that size (use it for fixed-size games). `wm_setrect` takes screen coords of the outer frame.
* Styles: `WS_OVERLAPPED` (sizable with min/max), `WS_FIXEDWIN` (thin border, caption, sysmenu, minimize;
  good for games like Minesweeper), add `WS_VSCROLL/WS_HSCROLL` for window scroll bars,
  `WS_IDLE` to receive `WM_IDLE` on every main loop iteration (animations).
* `w->bg` = client erase colour before WM_PAINT: `BG_WINDOW` (default, white), `BG_FACE` (button face),
  `BG_WORK`, an explicit colour 0..15, or `BG_NONE` if you paint every pixel yourself (faster).
* **Painting**: never draw outside `WM_PAINT`. The compositor may call WM_PAINT many times per
  frame with different clip rectangles (the screen is built in 64-pixel bands for flicker-free
  output), so WM_PAINT must draw the complete client area from the current state and must be
  reasonably fast; skip invisible parts with `g_visible(x,y,w,h)`. To update, change state and
  call `wm_invalrect(w, x, y, w, h)` (client coords) or `wm_invalidate(w)` (whole window).
  The screen is updated at the end of each main loop iteration.
  If you change the clip/origin inside WM_PAINT use `GSTATE gs; g_save(&gs); g_cliprel(...); ... g_restore(&gs);`.
* Drawing primitives (`g_fill`, `g_rect`, `g_line`, `g_ellipse`, `g_polygon`, `g_text`, `g_image`, `g_bevel`,
  `g_button`, `g_dither`, `g_invert`, `g_focusrect` ...) are listed in WRLD.H. `g_target(img)` redirects drawing
  into an `IMAGE` (e.g. an off-screen canvas, works outside WM_PAINT; restore with `g_restore`).
  Colours: 16 standard Windows colours `C_BLACK..C_WHITE`; system colours via `SYSC(SC_xxx)` -
  use system colours for UI parts so the Control Panel colour schemes apply.
* Fonts: `FNT_SYSTEM` (proportional 16px, default UI font), `FNT_FIXED` (8x16), `FNT_TERMINAL` (8x14),
  `FNT_SANS` (proportional 14px, small labels), `FNT_SMALL` (8x8), stroked scalable `FNT_TRIPLEX`,
  `FNT_SANSSERIF`, `FNT_GOTHIC`, `FNT_SCRIPT` with `FONT(id, pixelsize, style)`. Styles `FS_BOLD|FS_ITALIC|FS_ULINE`.
  `t_width(font, s)`, `t_height(font)`.
* Mouse: `WM_LBUTTONDOWN/UP`, `WM_MOUSEMOVE`, `WM_RBUTTONDOWN/UP`, `WM_LBUTTONDBLCLK`
  (return 1 if you handled the double click, else you get a WM_LBUTTONDOWN instead).
  After a button-down in your client you automatically get all mouse moves until the button-up.
  Globals: `ms_b` (bit0 left, bit1 right), `kb_shift` (KS_SHIFT/KS_CTRL/KS_ALT). Cursor shape: `w->cursor = CUR_CROSS` etc.
* Keyboard: `WM_KEY` with key code: ASCII for printable/control chars (Enter=13, Esc=27, BS=8, Ctrl+C=3),
  `K_UP`, `K_F2` ... for extended keys. Return 1 if handled. Alt+letter opens menus automatically.
* Menus: static `MENUITEM` arrays (`"&Text\tAccel"`, `"-"` separator, NULL terminator), `w->menu = bar;`.
  Commands arrive as `WM_COMMAND` (a = id, b = 0). Set check/gray state on `WM_INITMENU`
  (or any time) with `menu_check(bar, id, on)` / `menu_gray(bar, id, on)` - the arrays are shared
  by all instances, so set the flags from the instance state in WM_INITMENU.
  Accelerator keys (like F2 or Ctrl+O) are not automatic: handle them in WM_KEY.
* Timers: `wm_settimer(w, ms)` -> periodic `WM_TIMER` (55 ms resolution); `tick_ms()` = milliseconds.
* Dialogs: `msgbox(w, text, title, MB_OK|MB_ICONINFO)` returns IDOK/IDCANCEL/IDYES/IDNO.
  `inputbox`, `filedlg(w, "Open", path, "Text Files (*.TXT)|*.TXT|All Files (*.*)|*.*", save)`,
  `fontdlg`, `colordlg`, `aboutbox(w, "App name", "extra text", icon)`.
  Custom modal dialog: `d = dlg_create(owner, title, cw, ch, myproc, data)`, add controls with
  `ctl_add(d, CT_BUTTON, id, x, y, w, h, "&Text", flags)` etc., then `r = dlg_run(d)`;
  in `myproc` handle `WM_COMMAND` (a = control id, b = CN_CLICKED/CN_CHANGE/CN_SELCHANGE/CN_DBLCLK),
  read values with `ctl_getvalue`, `ctl_gettext`, end with `dlg_end(d, IDOK)`, and pass everything else to
  `dlg_defproc`. Buttons with id IDOK/IDCANCEL end the dialog automatically through dlg_defproc.
  Standard sizes: buttons 76x26, edit/combo height 24, labels 18.
  Controls also work inside normal windows (Control Panel style).
* Settings: `cfg` is WRLD.INI - use your own section: `ini_getint(cfg, "Solitaire", "Back", 0)`, `ini_setint(...)`.
  It is saved on exit.
* Icons: `icon_get("SOL")` loads `DISK\WRLD\ICONS\SOL.BMP` (cached, do not free).
  Images: `img_new`, `img_load`, `img_save`, `img_get/img_set`, `img_free`.
* Sound: `wm_beep()`, or short `sound(freq); delay(ms); nosound();` (keep delays tiny, < 60 ms) and respect `cfg_sound`.
* Random numbers: `srand((unsigned)tick_ms()); rand()`.
* Direct drawing (only for special effects like Solitaire's bouncing cards):
  `wm_direct(w, &clientrect, fn, ctx)` calls `fn(w, ctx)` to draw on top of what is on screen inside
  `clientrect` (client coords); returns 0 when the window is obscured. Normal WM_PAINT repaint erases it.
* About boxes: Help > About should call `aboutbox(w, "Solitaire", "...", w->icon)`.
