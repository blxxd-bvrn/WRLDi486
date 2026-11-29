/* MUSIC.H - Classic WRLD Music Maker: shared definitions */
#ifndef MUSIC_H
#define MUSIC_H

#define MM_TPS    4                 /* ticks per step (1/16 note) */
#define MM_TPB    16                /* ticks per beat */
#define MM_CH     15                /* channels */
#define MM_PAT    64                /* patterns */
#define MM_SND    32                /* custom FM sounds */
#define MM_TRK    8                 /* song tracks */
#define MM_BARS   128               /* song length in bars */
#define MM_BLK    256               /* song blocks */
#define MM_MAXN   2000              /* notes per pattern */
#define MM_CLIPS  16                /* audio (vocal) clips */

#define MT_GM     0                 /* General MIDI instrument */
#define MT_DRUM   1                 /* General MIDI drum kit */
#define MT_FM     2                 /* custom FM sound */

typedef struct { BYTE ch, key, vel, sel; WORD start, len; } MNOTE;
typedef struct { char name[16]; int len; MNOTE far *n; int nn, cap; } MPAT;
typedef struct { char name[16]; BYTE r[11]; BYTE fixed, fixkey; } MSOUND;
typedef struct { char name[16]; BYTE type, prog, snd, vol, pan, key, mute, solo; } MCHAN;
typedef struct { BYTE trk, pat; WORD bar; } MBLOCK;
typedef struct { char file[80]; BYTE trk; WORD bar; long frames; unsigned rate; } MCLIP;

typedef struct {
    char name[32];
    int tempo, bpb;
    int nch;
    MCHAN ch[MM_CH];
    int nsnd;
    MSOUND snd[MM_SND];
    int npat;
    MPAT pat[MM_PAT];
    int nblk;
    MBLOCK blk[MM_BLK];
    int nclip;
    MCLIP clip[MM_CLIPS];
    char trkname[MM_TRK][12];
    BYTE trkmute[MM_TRK];
    int dirty;
    char path[80];
} MSONG;

typedef struct {
    int playing, mode, rec, loop, metro, clipon, vocal;
    long tick, tick0, t0, end, start;
    int pat;
} MPLAY;

/* sound hardware (SOUND.C) */
extern int mpu_ok, opl_ok;
int  snd_init(void);
void snd_done(void);
long snd_ms(void);
void midi_msg(int st, int d1, int d2);
void midi_alloff(void);
void fm_note_on(int tag, BYTE *r, int key, int vel);
void fm_note_off(int tag);
void fm_alloff(void);
void spk_on(int tag, int key);
void spk_off(int tag);

/* model / engine (MUSIC.C) */
extern MPLAY mp;
extern int mm_device;               /* 0 auto (MIDI+FM), 1 FM only, 2 PC speaker */
extern char *gm_names[128];
extern char *drum_names[128];
int   mm_loadnames(void);
MSONG *mm_new(void);
void  mm_free(MSONG *s);
int   mm_load(MSONG *s, const char *path);
int   mm_save(MSONG *s, const char *path);
int   mm_export_midi(MSONG *s, const char *path);
int   mm_import_midi(MSONG *s, const char *path);
int   mm_addnote(MPAT *p, int ch, int start, int len, int key, int vel);
void  mm_delnote(MPAT *p, int i);
int   mm_newpattern(MSONG *s, const char *name, int len);
void  mm_delpattern(MSONG *s, int i);
int   mm_clonepattern(MSONG *s, int i);
int   mm_addchannel(MSONG *s, const char *name, int type, int prog, int key);
void  mm_delchannel(MSONG *s, int ci);
void  mm_swapchannels(MSONG *s, int a, int b);
int   mm_patbars(MSONG *s, int pi);
int   mm_tpbar(MSONG *s);
long  mm_songend(MSONG *s);
int   mm_blockat(MSONG *s, int trk, int bar);
int   mm_addsound(MSONG *s, int preset);
int   mm_clipbars(MSONG *s, int ci);
int   mm_clipat(MSONG *s, int trk, int bar);
void  mm_clip_refresh(MSONG *s, int ci);
int   mm_addclip(MSONG *s, const char *file, int trk, int bar);
void  mm_delclip(MSONG *s, int ci);
int   mm_npresets(void);
const char *mm_preset_name(int i);
void  mm_preset(int i, MSOUND *d);
void  mm_play(MSONG *s, int mode, long from);
void  mm_stop(MSONG *s);
int   mm_update(MSONG *s);
void  mm_preview(MSONG *s, int ci, int key, int vel, int ms);
void  mm_preview_off(MSONG *s);
void  mm_setup_midi(MSONG *s);
void  mm_note_on(MSONG *s, int ci, int key, int vel);
void  mm_note_off(MSONG *s, int ci, int key);
void  key_name(int key, char *out);
int   parse_key(const char *s);

/* dialogs (MUSDLG.C) */
int  mm_channel_dlg(WINDOW *w, MSONG *s, int ci);
void mm_sound_editor(WINDOW *w, MSONG *s, int si);
int  mm_pattern_dlg(WINDOW *w, MSONG *s, int pi);
int  mm_project_dlg(WINDOW *w, MSONG *s);

#endif
