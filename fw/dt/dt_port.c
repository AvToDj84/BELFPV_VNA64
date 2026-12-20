/* Modified 2026-12 for BELFPV_VNA64 (github.com/AvToDj84/BELFPV_VNA64). */
/* FPV antenna screens on AetherVNA: menu, antenna check over a selectable
 * range, video channel table, port 1 calibration wizard. Screen toolkit, fonts
 * and wizard screen: DipStick by HamRadioDude.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>
#include <math.h>
#include "../vna.h"
#include "../lcd.h"
#include "../hw.h"
#include "dt_port.h"
#include "dt_screens.h"
#include "dt_qr.h"

int store_save(int n);                       /* store.c: slot 0 is recalled at power-on */
int store_recall(int n);                     /* store.c: sweep, settings and calibration of slot n */
int store_slot_info(int n, uint64_t *start, uint64_t *stop, int *points, uint8_t *have);   /* store.c: 0 if slot n holds a record */
#define NSLOT 7
int dt_store_save(const void *p, int n);     /* store.c: our settings, their own sector */
int dt_store_load(void *p, int n);

#define SWR_OK 2.0f
#define NRANGE 4                             /* "works here" rows */
#define MHZ 1000000u

/* Ranges in MHz: everything the device can do, slices of it, and three of the user's own.
 * { 0, 6300 } is the whole device range (50 kHz - 6.3 GHz). */
typedef struct { uint16_t lo, hi; } mhz_t;
/* One calibration per range, kept in the flash slot with the range's number (0-6, shown in front of it in the list):
 * All + 4 ranges + 2 custom = 7 slots.
 * Each range is at most 1400 MHz wide (2800 with 401 points) so its grid step stays within 7 MHz, and the
 * channel tables (5.8 GHz, 1.2 GHz) sit inside one of them and are calibrated on it. */
static const mhz_t preset[] = { { 0, 6300 }, { 50, 1000 }, { 1000, 2000 }, { 2000, 4200 }, { 4900, 6300 } };   /* 2-4.2 GHz: room for the 3.3 GHz table up to 4080 */
#define NPRE ((int)(sizeof preset / sizeof preset[0]))
#define NCUST 2
#define NKEEP 3                              /* custom ranges in the settings sector: its layout never changes */
#define NR (NPRE + NCUST)
static mhz_t custom[NCUST], edit;
static uint8_t range_i, edit_i, edit_field, chan_i, edit_key, edit_fresh, edit_bad;
static uint16_t trim_tgt;                    /* trim advice: the channel tapped in the table, MHz; 0: the table's middle */

/* video channels, MHz: the common 5.8 GHz table and the usual 1.2 GHz set */
#define NB58 7
static const uint16_t ch58[NB58][8] = {
    { 5865, 5845, 5825, 5805, 5785, 5765, 5745, 5725 },   /* A */
    { 5733, 5752, 5771, 5790, 5809, 5828, 5847, 5866 },   /* B */
    { 5705, 5685, 5665, 5645, 5885, 5905, 5925, 5945 },   /* E */
    { 5740, 5760, 5780, 5800, 5820, 5840, 5860, 5880 },   /* F */
    { 5658, 5695, 5732, 5769, 5806, 5843, 5880, 5917 },   /* R */
    { 5362, 5399, 5436, 5473, 5510, 5547, 5584, 5621 },   /* L */
    { 4990, 5020, 5050, 5080, 5110, 5140, 5170, 5200 },   /* X */
};
static const char ch58_name[NB58][2] = { "A", "B", "E", "F", "R", "L", "X" };
static const uint16_t ch12[1][8] = { { 1080, 1120, 1160, 1200, 1240, 1280, 1320, 1360 } };
/* 3.3 GHz video, MHz: 2870-4080 in 40 MHz steps (31 channels), 8 per row, 0 = unused cell.
 * Must stay inside preset 3 (2000-4200 MHz), the range this table is calibrated on. */
#define NB33 4
static const uint16_t ch33[NB33][8] = {
    { 2870, 2910, 2950, 2990, 3030, 3070, 3110, 3150 },
    { 3190, 3230, 3270, 3310, 3350, 3390, 3430, 3470 },
    { 3510, 3550, 3590, 3630, 3670, 3710, 3750, 3790 },
    { 3830, 3870, 3910, 3950, 3990, 4030, 4070,    0 },
};
/* 2.4 GHz video, MHz: 2200-2500 in 20 MHz steps (16 channels). Shares preset 3 (2.00-4.20 GHz) with 3.3 GHz. */
static const uint16_t ch24[2][8] = {
    { 2200, 2220, 2240, 2260, 2280, 2300, 2320, 2340 },
    { 2360, 2380, 2400, 2420, 2440, 2460, 2480, 2500 },
};
/* ELRS control links, MHz, on preset 1 (50-1000 MHz). One row each, 8 cells across the band ELRS hops in:
 * EU 868 (863-870, 1 MHz apart) and FCC 915 (903.5-926.9, every 3 MHz). An RX or TX antenna is tuned to the
 * band, not to one cell: the table shows how flat it is across the band, the trim advice where its dip is. */
static const uint16_t ch868[1][8] = { { 863, 864, 865, 866, 867, 868, 869, 870 } };
static const uint16_t ch915[1][8] = { { 904, 907, 910, 913, 916, 919, 922, 925 } };
/* The channel tables. Which one is shown follows the chosen range (chan_auto). On a range that holds more
 * than one (2.00-4.20 GHz: 2.4 and 3.3; All frequencies: all) the antenna's SWR dip picks; on those and on a
 * range with none the jog steps through them by hand. */
typedef struct {
    const uint16_t (*t)[8]; uint8_t rows; const char (*names)[2];
    mhz_t span;                              /* the sweep of the table screen */
    uint8_t pre;                             /* the preset it is calibrated on */
    const char *uk, *en;
} chan_tab_t;
static const chan_tab_t chans[] = {
    { ch58, NB58, ch58_name, { 4950, 6000 }, 4, "5.8 ГГц", "5.8 GHz" },
    { ch12, 1,    0,         { 1050, 1390 }, 2, "1.2 ГГц", "1.2 GHz" },
    { ch33, NB33, 0,         { 2830, 4110 }, 3, "3.3 ГГц", "3.3 GHz" },
    { ch24, 2,    0,         { 2160, 2540 }, 3, "2.4 ГГц", "2.4 GHz" },
    { ch868, 1,   0,         {  850,  885 }, 1, "868 МГц", "868 MHz" },   /* ELRS EU */
    { ch915, 1,   0,         {  890,  940 }, 1, "915 МГц", "915 MHz" },   /* ELRS FCC */
};
#define NCHAN ((int)(sizeof chans / sizeof chans[0]))

enum { V_MENU, V_CHECK, V_CHAN, V_RANGES, V_EDIT, V_CAL, V_CALDONE, V_SET, V_SAVEASK, V_ABOUT, V_CABLE, V_LOSS, V_AUTO };
/* the screens that measure: they sweep, follow the jog through the ranges and open the calibration */
static int live(int v) { return v == V_CHECK || v == V_CHAN || v == V_CABLE || v == V_LOSS || v == V_AUTO; }
#ifndef GIT_VERSION                          /* the host simulator */
#define GIT_VERSION "sim"
#endif
static uint8_t save_state, usb_was;             /* 0 not saved, 1 saved, 2 failed */
static uint8_t saved_slot;                      /* the slot the last save went to */
static char saved_buf[40];                     /* "saved, slot N" (Ukrainian: 2 bytes a letter) */
static uint8_t cal_step, cal_done, cal_warn, cal_busy, cal_from, cal_slot;
static uint16_t cal_sb_lo, cal_sb_hi;       /* cal_warn 6: the points where OPEN and SHORT read alike */
enum { AUTO_SCAN = 1, AUTO_NODIP, AUTO_NOCAL, AUTO_NONE };
static uint8_t auto_state, auto_note;   /* auto_note: the screen Auto opened shows what it found, until the next input */
static void auto_start(void); static void auto_sweep_done(void); static void auto_cancel(void);
static void draw_auto(void); static const char *auto_text(void);
static uint8_t cal_thru_only;                  /* the wizard opened on the THRU step, for the port 1 calibration in memory */
static uint8_t active, view, sel, have, dirty;
static uint32_t seen;
static sweep_cfg_t saved_cfg;
static uint8_t saved_running;
static char name_buf[NR + 1][22], cal_buf[NCUST][32];

int dt_active(void) { return active; }

/* Battery: sampled on its own clock (not when a screen is drawn), median of 9,
 * slowly averaged, never while the panel is touched, shown in steps of 5%. */
static float batt_v; static uint32_t batt_ms; static int8_t batt_shown = -1;
static void batt_tick(void)
{
    if (batt_shown >= 0 && ms_ticks - batt_ms < 500) return;
    if (tsc_read(0xB0) >= 40) return;
    batt_ms = ms_ticks;
    float v[9];
    for (int n = 0; n < 9; n++) {            /* insertion sort */
        float x = vbat_volts(); int k = n;
        while (k && v[k - 1] > x) { v[k] = v[k - 1]; k--; }
        v[k] = x;
    }
    batt_v = batt_shown < 0 ? v[4] : batt_v + (v[4] - batt_v) * 0.1f;
    float pct = (batt_v - 3.35f) * 125.0f;   /* LiPo, roughly: 3.35 V empty, 4.15 V full */
    pct = pct < 0 ? 0 : pct > 100 ? 100 : pct;
    if (batt_shown < 0 || fabsf(pct - batt_shown) > 4.0f) { batt_shown = (int8_t)(5 * (int)((pct + 2.5f) / 5)); dirty = 1; }
}
static void render(void);
static int cal_covers(uint64_t lo, uint64_t hi);
/* Loss / Gain: the calibration in memory has the THRU step, so S21 is corrected too. Open, short, load and
 * thru are solved the full way (cal_solve) by store_recall and by the wizard; the port 1 terms come out the
 * same as cal_solve1's (vna.c solve_terms: e00, e11, de first, the port 2 terms after). */
static int cal_thru(void) { return (cal_have & 15) == 15; }
static int slot_for(uint64_t lo, uint64_t hi, int own);
static void ensure_cal(uint64_t lo, uint64_t hi, int n, int own);
static char *add(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }

static mhz_t range_of(int i) { return i < NPRE ? preset[i] : custom[i - NPRE]; }
static const char *range_name(int i)
{
    mhz_t r = range_of(i); char *p = name_buf[i];
    if (!r.lo && i < NPRE) return TR("Усі частоти", "All frequencies");
    if (r.lo >= 1000) {
        p = dt_fmt_fixed(p, r.lo / 1000.0f, 2); p = add(p, "-"); p = dt_fmt_fixed(p, r.hi / 1000.0f, 2); add(p, TR(" ГГц", " GHz"));
    } else { p = dt_fmt_uint(p, r.lo); p = add(p, "-"); p = dt_fmt_uint(p, r.hi); add(p, TR(" МГц", " MHz")); }
    return name_buf[i];
}

/* can range i be measured with the calibration we have? */
static int range_cal(int i)
{
    mhz_t r = range_of(i);
    if (!r.hi) return 0;
    uint64_t lo = r.lo ? (uint64_t)r.lo * MHZ : FREQ_MIN, hi = (uint64_t)r.hi * MHZ;
    return cal_covers(lo, hi) || slot_for(lo, hi, i) >= 0;      /* in memory, or in a slot: it is recalled when the range opens */
}

/* the sweep a view needs */
static void want(int v, uint64_t *lo, uint64_t *hi, int *pts_n)
{
    mhz_t r = v == V_CHAN ? chans[chan_i].span : range_of(range_i);
    *lo = r.lo ? (uint64_t)r.lo * MHZ : FREQ_MIN; *hi = (uint64_t)r.hi * MHZ;
    *pts_n = r.hi - r.lo > 1400 ? 401 : 201;      /* 1400 MHz in 200 steps is 7 MHz: the widest step a calibration can be interpolated from */
}
static void set_sweep(uint64_t lo, uint64_t hi, int n)
{
    if (sweep_cfg.start == lo && sweep_cfg.stop == hi && sweep_cfg.points == n) return;
    sweep_cfg.start = lo; sweep_cfg.stop = hi; sweep_cfg.points = (uint16_t)n;
    vna_restart();
    have = 0; seen = sweep_count;
}
/* the range a view works on: a channel table sits inside a preset */
static int range_target(int v) { return v == V_CHAN ? chans[chan_i].pre : range_i; }
static void go(int v)
{
    uint64_t lo, hi; int n;
    view = (uint8_t)v; sel = 0; dirty = 1;
    if (live(v) || v == V_MENU) {
        want(v, &lo, &hi, &n); set_sweep(lo, hi, n);
        ensure_cal(lo, hi, n, range_target(v));        /* the saved calibration of the range, so the status bar is right from the start */
    }
    if (live(v) || !sweep_running) { have = 0; seen = sweep_count; vna_restart(); }   /* never show an old sweep, or one of a calibration part */
    sweep_running = 1;
}

/* language, custom ranges and the chosen range, kept over power off.
 * The opt byte: bit 0 unused (the removed trim hint), bit 1 the range numbers are of the 7-slot layout (older: ignored),
 * bits 4-7 the range + 1 (0: none saved). The sector's layout stays, so an older build still reads it. */
typedef struct { uint8_t en, opt; mhz_t custom[NKEEP]; } keep_t;
static uint8_t keep_failed, kept_range;      /* kept_range: range + 1 */
static void keep_save(void)
{
    kept_range = (uint8_t)(range_i + 1);
    keep_t k = { (uint8_t)dt_en, (uint8_t)(2 | kept_range << 4), { custom[0], custom[1], { 0, 0 } } };
    keep_failed = dt_store_save(&k, sizeof k) != 0;
}
static void keep_load(void)
{
    keep_t k;
    if (dt_store_load(&k, sizeof k)) return;
    dt_en = k.en & 1;
    for (int i = 0; i < NCUST; i++)
        if (k.custom[i].hi <= 6300 && k.custom[i].hi > k.custom[i].lo) custom[i] = k.custom[i];
    int r = k.opt & 2 ? (k.opt >> 4) - 1 : -1;
    if (r >= 0 && r < NR && (r < NPRE || custom[r - NPRE].hi)) { range_i = (uint8_t)r; kept_range = (uint8_t)(r + 1); }
}

static void pick_range(void)
{
    static uint8_t done;
    uint64_t cs, ce; int cn; cpx t[6];
    if (done) return;
    done = 1;
    keep_load();
    if (kept_range) return;                  /* the user's choice wins over the calibration's range */
    if (cal_range(&cs, &ce, &cn) || cal_terms_get(0, t)) return;
    mhz_t r = { (uint16_t)(cs / MHZ), (uint16_t)(ce / MHZ) };
    for (int i = 0; i < NPRE; i++)
        if (preset[i].lo == r.lo && preset[i].hi == r.hi) { range_i = (uint8_t)i; return; }
    for (int i = 0; i < NCUST; i++)
        if (custom[i].lo == r.lo && custom[i].hi == r.hi) { range_i = (uint8_t)(NPRE + i); return; }
    for (int i = 0; i < NCUST; i++)          /* never over a range the user saved */
        if (!custom[i].hi) { custom[i] = r; range_i = (uint8_t)(NPRE + i); return; }
}
void dt_start(void)
{
    saved_cfg = sweep_cfg; saved_running = sweep_running;
    active = 1; have = 0; seen = sweep_count;
    vna_fast = 1;                            /* SWR needs no 0.002 dB: up to 4x faster */
    pick_range();
    go(V_MENU);
}
static void stop_dt(void)
{
    sweep_cfg = saved_cfg; sweep_running = saved_running;
    vna_restart();
    active = 0; vna_fast = 0;
}

/* ---------- corrected reflection ---------- */
static cpx lerp(cpx a, cpx b, float t) { return c_mk(a.re + (b.re - a.re) * t, a.im + (b.im - a.im) * t); }
static uint64_t freq_at(int i) { return sweep_cfg.start + (sweep_cfg.stop - sweep_cfg.start) * (uint64_t)i / (sweep_cfg.points - 1); }
/* AetherVNA's error terms (e00, e11, de, e30, e22, e10e32), interpolated from the calibration's grid to point i.
 * Returns 0 when there is no calibration for its frequency. Shared by S11 (gamma_at) and S21 (dt_loss.inc). */
static int terms_at(int i, cpx e[6])
{
    uint64_t cs, ce; int cn;
    uint64_t f = freq_at(i);
    if (cal_range(&cs, &ce, &cn) || cn < 2 || f < cs || f > ce) return 0;
    float pos = (float)(f - cs) * (float)(cn - 1) / (float)(ce - cs);
    int k = (int)pos;
    if (k > cn - 2) k = cn - 2;
    cpx a[6], b[6];
    if (cal_terms_get(k, a) || cal_terms_get(k + 1, b)) return 0;
    float t = pos - (float)k;
    for (int j = 0; j < 6; j++) e[j] = lerp(a[j], b[j], t);
    return 1;
}
/* corrected reflection at point i; the raw ratio (and 0) when there is no calibration for it */
/* The pigtail: a cable between PORT 1 and the antenna, taken on the Cable loss screen (pig_take in
 * dt_cable.inc) and taken off every reflection the antenna screens read, so they show the antenna as
 * if it sat on the port. A model, not the measured points (no RAM for those): the one-way delay, the
 * phase of its open (or shorted) end at 0 Hz, and the one-way loss k * sqrt(f in GHz) dB, the conductor
 * loss that dominates thin coax. Kept in RAM only: off at every start. */
static struct { float tau_ns, phi0, k; uint16_t lo, hi; uint8_t on; } pig;
static uint8_t pig_msg;                      /* the Cable screen's answer to its PIG key, until the next input */
static int pig_here(void) { return pig.on && view != V_CABLE && view != V_LOSS; }
static float pig_loss(float ghz) { return pig.k * sqrtf(ghz); }
/* No powf, sinf, cosf: newlib's set errno, which links 1 KB of RAM (impure_data) we do not have, and 7 KB
 * of flash. 10^(dB/10) by the exp series (|dB| stays under about 15 here: 12 terms are plenty), and
 * sin/cos from a quadrant fold and short Taylor series (error under 1e-6). */
static float db_ratio(float db)              /* 10^(db/10) */
{
    if (db < 0) return 1.0f / db_ratio(-db);  /* the series alternates for a negative argument: inaccurate */
    float y = db * 0.23025851f, t = 1.0f, r = 1.0f;
    for (int n = 1; n < 13; n++) { t *= y / (float)n; r += t; }
    return r;
}
static cpx turn(float th)                    /* e^(j th) */
{
    th -= 6.28318531f * (float)(int)(th / 6.28318531f + (th >= 0 ? 0.5f : -0.5f));   /* to -pi..pi */
    float sg = 1.0f;
    if (th > 1.57079633f) { th = 3.14159265f - th; sg = -1.0f; }
    else if (th < -1.57079633f) { th = -3.14159265f - th; sg = -1.0f; }
    float x2 = th * th;
    float sn = th * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72 * (1 - x2 / 110)))));
    float cs = 1 - x2 / 2 * (1 - x2 / 12 * (1 - x2 / 30 * (1 - x2 / 56 * (1 - x2 / 90))));
    return c_mk(sg * cs, sn);
}
static cpx pig_strip(cpx g, uint64_t f)      /* G at the antenna = G measured / (T^2): the round trip undone */
{
    float ghz = (float)(f / 1000) * 1e-6f, s = db_ratio(pig_loss(ghz));
    g = c_mul(g, turn(4.0f * 3.14159265f * ghz * pig.tau_ns - pig.phi0));
    return c_mk(g.re * s, g.im * s);
}
static int corr_at(int i, cpx *g)            /* the calibrated reflection at PORT 1, no pigtail taken off */
{
    cpx m = pts[i].s11, e[6];
    *g = m;
    if (!terms_at(i, e)) return 0;
    *g = c_div(c_sub(m, e[0]), c_sub(c_mul(m, e[1]), e[2]));
    return 1;
}
static int gamma_at(int i, cpx *g)
{
    if (!corr_at(i, g)) return 0;
    if (pig_here()) *g = pig_strip(*g, freq_at(i));
    return 1;
}

/* A calibration that no longer fits. BAD: |G| over 1.15 cannot come from a passive part (antenna, cable,
 * open port), so at 4 or more points of a sweep the error terms are off: the unit warmed up, a standard
 * was loose. On the unit, a cable that read 0.7-0.9 below 5.5 GHz read 0.1-2.0 above it, with "temp moved".
 * OLD: the MCU sensor moved over CAL_OLD_MV since calibrating (vna.c's own warning, 4 mV, is for
 * 0.02 dB at the low end; 20 mV is a few degrees, what shows at 5.8 GHz). */
#define CAL_OLD_MV 20.0f
static uint8_t cal_bad;
static void cal_check(void)
{
    int n = 0; cpx g;
    for (int i = 0; i < sweep_cfg.points && n < 4; i++)
        if (corr_at(i, &g) && c_abs2(g) > 1.15f * 1.15f) n++;
    if ((n >= 4) != cal_bad) { cal_bad = (uint8_t)(n >= 4); dirty = 1; }
}
static int cal_old(void) { float d; return cal_temp_delta(&d) == 0 && (d > CAL_OLD_MV || d < -CAL_OLD_MV); }

static float swr_of(cpx g)
{
    float a = sqrtf(c_abs2(g));
    return a >= 0.999f ? INFINITY : (1.0f + a) / (1.0f - a);
}
static float swr_at(int i) { cpx g; gamma_at(i, &g); return swr_of(g); }
static uint64_t step_hz(void) { return (sweep_cfg.stop - sweep_cfg.start) / (sweep_cfg.points - 1); }
static float swr_f(uint64_t f)               /* between two points; <0 outside the sweep */
{
    if (f < sweep_cfg.start || f > sweep_cfg.stop) return -1.0f;
    float pos = (float)(f - sweep_cfg.start) / (float)step_hz();
    int k = (int)pos;
    if (k > sweep_cfg.points - 2) k = sweep_cfg.points - 2;
    float a = swr_at(k), b = swr_at(k + 1), t = pos - (float)k;
    if (isinf(a) || isinf(b)) return t < 0.5f ? a : b;
    return a + (b - a) * t;
}
/* SWR 2.0 between point i (inside) and its neighbour j (outside) */
static uint64_t cross(int i, int j)
{
    float si = swr_at(i), sj = swr_at(j);
    float t = isinf(sj) ? 0.0f : (SWR_OK - si) / (sj - si);
    if (!(t >= 0)) t = 0;                    /* NaN too */
    if (t > 1) t = 1;
    return (uint64_t)((int64_t)freq_at(i) + (int64_t)(t * (float)((int64_t)freq_at(j) - (int64_t)freq_at(i))));
}

/* where the antenna works: the best point and up to 4 stretches with SWR <= 2 */
#define NRANGE 4
typedef struct { uint64_t lo, hi, best; float swr; } range_t;
typedef struct { uint64_t best; float swr; int n, full; range_t r[NRANGE]; } res_t;   /* full: points that reflect everything */
static void find(res_t *R)
{
    int n = sweep_cfg.points;
    R->swr = INFINITY; R->best = 0; R->n = 0; R->full = 0;
    for (int i = 0; i < n; i++) {
        float s = swr_at(i);
        if (isinf(s)) R->full++;
        if (s < R->swr) { R->swr = s; R->best = freq_at(i); }
        if (!(s <= SWR_OK)) continue;       /* NaN too: a dead reference path is no "works here" */
        int l = i, imin = i; float smin = s;
        while (i < n - 1 && swr_at(i + 1) <= SWR_OK) { i++; s = swr_at(i); if (s < smin) { smin = s; imin = i; } }
        if (smin < R->swr) { R->swr = smin; R->best = freq_at(imin); }
        range_t g = { l ? cross(l, l - 1) : freq_at(0), i < n - 1 ? cross(i, i + 1) : freq_at(n - 1), freq_at(imin), smin };
        int k = R->n;                                        /* keep the best ones, best first */
        if (k < NRANGE) R->n++;
        else if (R->r[--k].swr <= g.swr) continue;          /* full, and no better than the worst */
        while (k > 0 && R->r[k - 1].swr > g.swr) { R->r[k] = R->r[k - 1]; k--; }
        R->r[k] = g;
    }
}

/* best channel of a table by SWR; returns its MHz, 0 if none is inside the sweep */
static uint16_t best_channel(const uint16_t (*t)[8], int rows, int *row, int *col, float *swr)
{
    uint16_t best = 0; *swr = INFINITY;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < 8; c++) {
            if (!t[r][c]) continue;              /* an unused cell of a short table */
            float s = swr_f((uint64_t)t[r][c] * 1000000u);
            if (s >= 0 && s < *swr) { *swr = s; best = t[r][c]; *row = r; *col = c; }
        }
    return best;
}

/* ---------- drawing ---------- */
/* does a calibration made on cs..ce with cn points serve lo..hi? Between its points the error terms
 * are interpolated: past ~7 MHz that lies, so only the identical sweep or a fine grid will do. */
static int span_ok(uint64_t cs, uint64_t ce, int cn, uint64_t lo, uint64_t hi)
{
    if (cn < 2 || cs > lo || ce < hi) return 0;
    return (cs == lo && ce == hi) || (ce - cs) / (uint64_t)(cn - 1) <= 7u * MHZ;
}
static int cal_covers(uint64_t lo, uint64_t hi)
{
    uint64_t cs, ce; int cn; cpx t[6];
    if (cal_range(&cs, &ce, &cn) || cal_terms_get(0, t)) return 0;
    return span_ok(cs, ce, cn, lo, hi);
}
/* The flash slot that holds a calibration serving lo..hi (open, short and load measured). The range's own
 * slot (its number) wins, and the very same sweep wins over a wider one; of the rest the lowest slot. -1: none.
 * A slot other than its own can serve too: a custom range inside a preset, or a slot saved by v0.1.2. */
static int slot_for(uint64_t lo, uint64_t hi, int own)
{
    int best = -1, score = -1;
    for (int n = 0; n < NSLOT; n++) {
        uint64_t cs, ce; int cn; uint8_t have;
        if (store_slot_info(n, &cs, &ce, &cn, &have) || (have & 7) != 7 || !span_ok(cs, ce, cn, lo, hi)) continue;
        int s = 4 * (view == V_LOSS && (have & 15) == 15) + 2 * (cs == lo && ce == hi) + (n == own);   /* Loss / Gain: one with THRU first */
        if (s > score) { best = n; score = s; }
    }
    return best;
}
/* Bring back the saved calibration a range needs when the one in memory does not serve it. The recall
 * also brings back that calibration's own sweep, so the sweep the view wants is set again. */
static void ensure_cal(uint64_t lo, uint64_t hi, int n, int own)
{
    if (cal_covers(lo, hi) && (view != V_LOSS || cal_thru())) return;
    int s = slot_for(lo, hi, own);
    if (s < 0) return;
    if (cal_covers(lo, hi)) {                /* Loss / Gain: swap the one in memory only for one with the THRU step */
        uint64_t cs, ce; int cn; uint8_t h;
        if (store_slot_info(s, &cs, &ce, &cn, &h) || (h & 15) != 15) return;
    }
    if (store_recall(s) < 0) return;
    set_sweep(lo, hi, n);
}
static int cal_ok(void)
{
    uint64_t lo, hi; int n;
    want(live(view) ? view : V_CHECK, &lo, &hi, &n);
    return cal_covers(lo, hi);
}
static const char *chan_name(void) { return TR(chans[chan_i].uk, chans[chan_i].en); }
/* the tables the chosen range holds: bit i set when table i lies inside it */
static unsigned chan_fit(void)
{
    mhz_t r = range_of(range_i); unsigned m = 0;
    for (int i = 0; i < NCHAN; i++)
        if (chans[i].span.lo < r.hi && chans[i].span.hi > r.lo) m |= 1u << i;
    return m;
}
/* the table follows the range: one table in it, that one; else the one already shown stays */
/* the deepest SWR dip of the range's own sweep, MHz; 0 when there is none to go by (no whole sweep of the
 * range, not calibrated, or nothing under SWR 3: no antenna) */
static uint32_t dip_mhz(void)
{
    uint64_t lo, hi; int n, b = -1; float bs = 3.0f;
    want(V_CHECK, &lo, &hi, &n);
    if (!have || sweep_cfg.start != lo || sweep_cfg.stop != hi || !cal_covers(lo, hi)) return 0;
    for (int i = 0; i < sweep_cfg.points; i++) { float v = swr_at(i); if (v >= 1.0f && v < bs) { bs = v; b = i; } }
    return b < 0 ? 0 : (uint32_t)((sweep_cfg.start + (uint64_t)b * step_hz()) / MHZ);
}
/* the table for the range: the only one that fits, else the one around dip d (MHz), else the nearest to it */
static void chan_pick(uint32_t d)
{
    unsigned m = chan_fit(); uint32_t bd = UINT32_MAX;
    if (!m) return;
    if (!(m & (m - 1))) { for (int i = 0; i < NCHAN; i++) if (m >> i & 1) chan_i = (uint8_t)i; return; }
    if (!d) { if (!(m >> chan_i & 1)) for (int i = NCHAN - 1; i >= 0; i--) if (m >> i & 1) chan_i = (uint8_t)i; return; }
    for (int i = 0; i < NCHAN; i++) {        /* the table around the dip, else the nearest one */
        if (!(m >> i & 1)) continue;
        uint32_t lo = chans[i].span.lo, hi = chans[i].span.hi, e = d < lo ? lo - d : d > hi ? d - hi : 0;
        if (e < bd) { bd = e; chan_i = (uint8_t)i; }
    }
}
static void chan_auto(void) { chan_pick(dip_mhz()); }
/* the jog or the arrow keys on the table screen: only when the range does not pick one table */
static void chan_step(int d)
{
    unsigned m = chan_fit();
    if (m && !(m & (m - 1))) return;
    chan_i = (uint8_t)((chan_i + d + NCHAN) % NCHAN); go(V_CHAN);
}
/* the range the wizard calibrates, and so the slot its calibration goes to: the one on screen (see range_target) */
static const char *cal_name(void) { return range_name(cal_slot); }

static void model(dt_model_t *M)
{
    memset(M, 0, sizeof *M);
    M->theme = 0; M->battery = batt_shown; M->usb = (uint8_t)usb_linked(); M->cal = (int8_t)cal_ok(); M->sel = sel;
    if (M->cal == 1 && live(view) && pig_here()) M->cal = 3;   /* CAL+PIG: the pigtail is taken off */
    if (M->cal == 1 || M->cal == 3) { if (cal_bad) M->cal = 5; else if (cal_old()) M->cal = 4; }   /* CAL BAD, CAL OLD */
    const char *back = TR("НАЗАД", "BACK"), *menu = TR("МЕНЮ", "MENU"), *cal = TR("КАЛ", "CAL");
    dt_item_t *it = M->items; const char **k = M->keys;
    M->screen = DT_SCR_MENU;
    switch (view) {
    case V_MENU:
        M->title = TR("ГОЛОВНЕ МЕНЮ", "MAIN MENU");
        it->label = TR("Авто: знайти діапазон", "Auto: find the band"); it++;
        it[0].label = TR("Перевірка антени", "Antenna Check");
        it[1].label = TR("Діапазон", "Range");                  it[1].value = range_name(range_i);
        it[2].label = TR("Таблиця каналів", "Channel table");                 it[2].value = chan_name();
        it[3].label = TR("Втрати кабелю", "Cable loss");            it[3].value = "PORT 1 " MDOT " S11";
        it[4].label = TR("Втрати / підсилення", "Loss / Gain");      it[4].value = "PORT 2 " MDOT " S21";
        it[5].label = TR("Калібрування", "Calibrate");          it[5].value = M->cal >= 4 ? TR("повторити", "redo") : M->cal ? TR("готово", "done") : TR("потрібно", "needed");
        it[6].label = TR("Налаштування", "Settings");
        it[7].label = "AetherVNA";
        M->n_items = 9; M->head = DT_HEAD_H;
        break;
    case V_RANGES:
        M->screen = DT_SCR_LIST; M->title = TR("ДІАПАЗОНИ", "RANGES"); M->numbered = 1;
        for (int i = 0; i < NR; i++) {
            it[i].value_good = (uint8_t)range_cal(i);        /* mark what is calibrated */
            if (i < NPRE) { it[i].label = range_name(i); if (it[i].value_good) it[i].value = TR("КАЛ", "CAL"); continue; }
            static const char *const uk[NCUST] = { "Свій 1", "Свій 2" }, *const en[NCUST] = { "Custom 1", "Custom 2" };
            it[i].label = TR(uk[i - NPRE], en[i - NPRE]);
            it[i].value = custom[i - NPRE].hi ? range_name(i) : TR("додати", "add");
            if (it[i].value_good) { add(add(cal_buf[i - NPRE], it[i].value), TR("  КАЛ", "  CAL")); it[i].value = cal_buf[i - NPRE]; }
        }
        M->n_items = NR; k[0] = back;
        break;
    case V_EDIT:                             /* the keypad is drawn by draw_edit() */
        M->screen = DT_SCR_LIST; M->title = TR("СВІЙ ДІАПАЗОН", "CUSTOM RANGE");
        k[0] = back;
        break;
    case V_SET:
        M->title = TR("НАЛАШТУВАННЯ", "SETTINGS");
        it[0].label = TR("Мова", "Language");        it[0].value = TR("Українська", "English");
        { char *p = dt_fmt_fixed(name_buf[NR], vbat_volts(), 2); add(p, TR(" В", " V")); }
        it[1].label = TR("Батарея", "Battery");      it[1].value = name_buf[NR];
        it[2].label = TR("Про прилад", "About");
        M->n_items = 3; k[0] = back;
        if (keep_failed) M->note = TR("Не вдалося зберегти налаштування.", "Could not save the settings.");
        break;
    case V_ABOUT:                            /* the text is drawn by draw_about() */
        M->screen = DT_SCR_LIST; M->title = TR("ПРО ПРИЛАД", "ABOUT");
        k[0] = back;
        break;
    case V_CAL:
        M->screen = DT_SCR_CAL_STEP; M->cal_name = cal_name();
        M->cal_step = cal_step; M->cal_done_mask = cal_done; M->cal_warn = cal_warn; M->cal_busy = cal_busy;
        M->cal_thru = cal_step == 3;
        if (cal_step == 3) {                 /* THRU: optional; no IGNORE, a THRU that hears nothing is never kept */
            k[0] = cal_thru_only ? back : TR("ПРОПУСТИТИ", "SKIP"); k[1] = TR("ВИМІРЯТИ", "MEASURE");
            break;
        }
        k[0] = back; k[1] = cal_warn ? TR("ІГНОРУВАТИ", "IGNORE") : TR("ВИМІРЯТИ", "MEASURE");
        if (cal_warn == 5) k[1] = TR("ПОВТОР OPEN", "REDO OPEN");   /* no IGNORE: it would save a calibration that reads SWR 1 */
        else if (cal_warn == 6) {            /* the title: where OPEN and SHORT read alike */
            static char sb[48];                  /* UK "SHORT збій 5.6-5.9 ГГц": Cyrillic is 2 bytes each */
            char *p = add(sb, "SHORT ");
            p = add(p, cal_sb_hi + 1 >= sweep_cfg.points ? TR("збій > ", "bad > ") : TR("збій ", "bad "));
            for (int j = 0; j < 2; j++) {
                if (j && cal_sb_hi + 1 >= sweep_cfg.points) break;
                if (j) p = add(p, "-");
                uint32_t mhz = (uint32_t)(freq_at(j ? cal_sb_hi : cal_sb_lo) / MHZ);
                p = mhz >= 1000 ? dt_fmt_fixed(p, (float)mhz / 1000.0f, 1) : dt_fmt_uint(p, mhz);   /* one decimal: the title fits */
                if (j || cal_sb_hi + 1 >= sweep_cfg.points) add(p, mhz >= 1000 ? TR(" ГГц", " GHz") : TR(" МГц", " MHz"));
            }
            M->note = sb;
            k[2] = TR("ПОВТОР SHORT", "REDO SHORT");
        }
        else if (cal_warn) k[2] = TR("ЩЕ РАЗ", "AGAIN");
        break;
    case V_CALDONE:
        M->title = TR("ВІДКАЛІБРОВАНО", "CALIBRATED");
        it[0].label = TR("Далі", "Continue"); it[0].value = cal_name();
        it[1].label = TR("Зберегти в прилад", "Save to device");
        { char *p = add(saved_buf, TR("слот ", "saved, slot ")); p[0] = (char)('0' + saved_slot); p[1] = 0; }
        it[1].value = save_state == 1 ? saved_buf : save_state ? TR("помилка", "failed") : "";
        it[2].label = TR("Головне меню", "Main menu");
        M->n_items = 3;
        M->note = TR("Без збереження калібрування діє до вимкнення.", "Without saving, it lasts until power off.");
        break;
    case V_SAVEASK:
        M->title = TR("ЗБЕРЕГТИ?", "SAVE?");
        it[0].label = TR("Ні", "No");
        it[1].label = TR("Так, зберегти", "Yes, save");
        M->n_items = 2;
        M->note = TR("Пише в слот приладу з номером цього діапазону (як у списку). Це той самий слот, що RECALL в AetherVNA. Калібрування цього діапазону замінюється, інші лишаються.",
                     "Writes to the flash slot with this range's number (as in the list). It is the same slot as RECALL in AetherVNA. This range's calibration is replaced, the others stay.");
        break;
    default: {                               /* the live screens: no list, only status bar and keys */
        int n = 0;
        M->screen = DT_SCR_LIST;
        if (view == V_AUTO) { M->title = TR("АВТО", "AUTO"); M->band = range_name(range_i); k[n++] = auto_state == AUTO_NOCAL ? cal : menu; if (auto_state == AUTO_NOCAL) k[n++] = menu; break; }
        M->title = view == V_CHAN ? TR("КАНАЛИ", "CHANNEL TABLE") : view == V_CABLE ? TR("КАБЕЛЬ", "CABLE LOSS")
                 : view == V_LOSS ? TR("ВТРАТИ", "LOSS / GAIN") : TR("АНТЕНА", "ANTENNA");   /* Ukrainian titles fit beside the widest range */
        M->band = view == V_CHAN ? chan_name() : range_name(range_i);
        k[n++] = DT_KEY_DOWN; k[n++] = DT_KEY_UP;
        if (view == V_CHECK && range_i >= NPRE && range_i < NR) k[n++] = TR("ЗМІНИТИ", "EDIT");
        if (view == V_CABLE) k[n++] = pig.on ? TR("БЕЗ PIG", "PIG OFF") : "PIG";   /* dt_cable.inc; VF: tap the length; CAL: hold the jog right */
        else k[n++] = view == V_LOSS && cal_ok() && !cal_thru() ? "THRU" : cal;   /* Loss / Gain: the wizard opens on THRU */
        k[n++] = menu;
        break; }
    }
}

#define C (&dt_themes[0])
static dt_color_t swr_color(float s) { return s <= 1.5f ? C->good : s <= 2.0f ? C->mid : C->warn; }
static void txt(int x, int y, const dt_font_t *f, dt_color_t c, int al, const char *s) { dt_text(x, y, f, c, al, dt_strdup(s)); }
static char *swr_str(char *p, float s) { return s < 9.995f ? dt_fmt_fixed(p, s, 2) : add(p, ">10"); }
static void range_str(char *b, const range_t *g)
{
    char *p;
    if (g->hi >= 1000000000u) { p = dt_fmt_fixed(b, (float)(g->lo / 1000) / 1e6f, 3); p = add(p, " - "); p = dt_fmt_fixed(p, (float)(g->hi / 1000) / 1e6f, 3); add(p, TR(" ГГц", " GHz")); }
    else { p = dt_fmt_fixed(b, (float)(g->lo / 1000) / 1e3f, 1); p = add(p, " - "); p = dt_fmt_fixed(p, (float)(g->hi / 1000) / 1e3f, 1); add(p, TR(" МГц", " MHz")); }
}

/* the big answer: the best frequency and its SWR */
/* the big answer on Check, Cable loss and Loss / Gain: one panel, 70 px (was 104), the number with its
 * unit on the left, two lines on the right; what is under it starts HERO_B */
#define HERO_B   92                          /* the panel's bottom (22 + 70) */
#define HERO_LBL 26                          /* the small label */
#define HERO_R1  44                          /* right-hand lines, big font */
#define HERO_R2  66
static void hero_panel(dt_color_t bar) { dt_rect(0, 22, DT_W, HERO_B - 22, C->panel); dt_rect(0, 22, 6, HERO_B - 22, bar); }
static void hero_num(const char *s, dt_color_t c, const char *unit)
{
    txt(12, 31, &dt_font_huge, c, DT_LEFT, s);   /* digits 45..79 */
    dt_text(12 + dt_text_width(&dt_font_huge, s) + 6, 31 + dt_font_huge.ascent - dt_font_big.ascent, &dt_font_big, C->muted, DT_LEFT, unit);
}
static void hero(const res_t *R)
{
    char b[48], *p;
    int ghz = R->best >= 1000000000u;
    hero_panel(swr_color(R->swr));
    if (auto_note) txt(14, HERO_LBL, &dt_font_small, C->accent_text, DT_LEFT, auto_text());
    else dt_text(14, HERO_LBL, &dt_font_small, C->muted, DT_LEFT, TR("НАЙКРАЩА ЧАСТОТА", "BEST FREQUENCY"));
    dt_fmt_fixed(b, (float)(R->best / 1000) / (ghz ? 1e6f : 1e3f), ghz ? 3 : 1);
    hero_num(b, C->strong, ghz ? TR("ГГц", "GHz") : TR("МГц", "MHz"));
    p = add(b, TR("КСХ ", "SWR ")); swr_str(p, R->swr);
    txt(DT_W - 14, HERO_R1, &dt_font_big, swr_color(R->swr), DT_RIGHT, b);
    dt_text(DT_W - 14, HERO_R2, &dt_font_big, swr_color(R->swr), DT_RIGHT,
            R->swr <= 1.5f ? TR("ДОБРЕ", "GOOD") : R->swr <= 2.0f ? TR("НОРМ", "OK") : TR("ПОГАНО", "POOR"));
}
/* the frequency axis under a graph box (also Loss / Gain's); returns the span */
static uint64_t freq_axis(int GX, int GW, int y0, int h)
{
    int mhz = sweep_cfg.stop <= 1000000000u;         /* axis units */
    uint64_t span = sweep_cfg.stop - sweep_cfg.start;
    for (int i = 0; i <= 4; i++) {
        int x = GX + i * (GW - 1) / 4;
        uint64_t f = sweep_cfg.start + span * (uint64_t)i / 4;
        char t[16];
        char *e = mhz ? dt_fmt_uint(t, (uint32_t)((f + MHZ / 2) / MHZ)) : dt_fmt_fixed(t, (float)(f / 1000) / 1e6f, 2);
        if (i == 4) add(e, mhz ? TR(" МГц", " MHz") : TR(" ГГц", " GHz"));   /* the unit on the last label, clear of the y labels */
        if (i > 0 && i < 4) dt_vdash(x, y0, h, 1, 2, 4, C->border);
        txt(x, y0 + h + 3, &dt_font_small, C->muted, i == 0 ? DT_LEFT : i == 4 ? DT_RIGHT : DT_CENTER, t);
    }
    return span;
}
/* SWR over the sweep, lowest of the points under each column. The top follows
 * the data (2, 3 or 4, never more), so the trace fills the box. */
static void graph(const res_t *R, int y0, int h)
{
    enum { N = 71, GX = 28, GW = 281 };
    int16_t pt[2 * N];
    float sw[N], max = 1.0f;
    int n = sweep_cfg.points;
    for (int k = 0; k < N; k++) {
        int a = k * n / N, b = (k + 1) * n / N;
        float v = 4.0f;
        for (int i = a; i < b && i < n; i++) { float x = swr_at(i); if (x < v) v = x; }
        sw[k] = v;
        if (v > max) max = v;
    }
    float top = max <= 2.0f ? 2.0f : max <= 3.0f ? 3.0f : 4.0f;
#define GY(v) (y0 + h - (int)(((v) - 1.0f) * h / (top - 1.0f)))
    static const float level[5] = { 1.0f, 1.5f, 2.0f, 3.0f, 4.0f };
    static const char *const mark[5] = { "1", "1.5", "2", "3", "4" };
    for (int i = 0; i < 5 && level[i] <= top; i++) {
        int y = GY(level[i]);
        if (i == 1 && h < (int)((top - 1.0f) * 28)) continue;     /* no room for the 1.5 label */
        dt_text(GX - 4, y - 8, &dt_font_small, i == 2 ? C->good : C->muted, DT_RIGHT, mark[i]);
        if (i && level[i] < top) {
            if (i == 2) dt_hdash(GX, y, GW, 1, 6, 3, C->good);
            else dt_hdash(GX, y, GW, 1, 2, 4, C->border);
        }
    }
    uint64_t span = freq_axis(GX, GW, y0, h);
    for (int i = 0; i < R->n; i++) {                 /* where it works: green along the bottom */
        int x1 = GX + (int)((float)(R->r[i].lo - sweep_cfg.start) / (float)span * (GW - 1));
        int x2 = GX + (int)((float)(R->r[i].hi - sweep_cfg.start) / (float)span * (GW - 1));
        dt_rect(x1, y0 + h - 4, x2 > x1 ? x2 - x1 + 1 : 2, 4, C->good);
    }
    dt_frame(GX, y0, GW, h, 1, C->border);
    for (int k = 0; k < N; k++) {
        pt[2 * k] = (int16_t)(GX + k * (GW - 1) / (N - 1));
        pt[2 * k + 1] = (int16_t)GY(sw[k] < top ? sw[k] : top);
    }
    dt_polyline(pt, N, 2, C->trace_color);
    if (R->swr <= top) {                             /* the best point */
        int x = GX + (int)((float)(R->best - sweep_cfg.start) / (float)span * (GW - 1));
        dt_vdash(x, y0, h, 1, 4, 3, C->strong);
        dt_rect(x - 3, GY(R->swr) - 3, 7, 7, C->strong);
    }
#undef GY
}
static void message(const char *big, const char *small)
{
    dt_text(DT_W / 2, 190, &dt_font_big, C->warn, DT_CENTER, big);
    dt_text(DT_W / 2, 222, &dt_font_body, C->para, DT_CENTER, small);
}
/* the share of the power that goes into the antenna (not radiated: its efficiency is unknown), 1 - |G|^2,
 * and the mismatch loss -10 log10 of that; "96 %" / "96 % \x80 -0.18 dB" */
static float power_in(float swr) { float g = (swr - 1.0f) / (swr + 1.0f); return swr >= 1.0f && swr < 1e6f ? 1.0f - g * g : 0.0f; }
static char *power_str(char *p, float swr, int db)
{
    float a = power_in(swr);
    p = dt_fmt_uint(p, (uint32_t)(a * 100.0f + 0.5f)); p = add(p, " %");
    if (db && a > 0.001f) { p = add(p, " " MDOT " " MINUS); p = dt_fmt_fixed(p, -10.0f * log10f(a), 2); p = add(p, TR(" дБ", " dB")); }
    return p;
}
static void channel_str(char *p, int row, int col, uint16_t mhz, float s, const char (*names)[2])
{
    p = add(p, names ? names[row] : "CH "); p = dt_fmt_uint(p, (uint32_t)(names ? col : row * 8 + col) + 1);   /* 2.4 / 3.3: CH 1-31 */
    p = add(p, " " MDOT " "); p = dt_fmt_uint(p, mhz);
    p = add(p, " " MDOT " "); swr_str(p, s);
}

/* ---------- trim advice ----------
 * For a linear antenna (whip, dipole, ground plane; a biquad roughly) the dip frequency goes as 1 / the
 * element length, so a dip x % under the target means the element is x % too long (DipStick's hint, aimed
 * at a channel instead of the middle of a range). Only up to 2.8 GHz: higher up the cut is a fraction of a
 * millimetre and the FPV antennas there (clover, pagoda, patch) are tuned by bending, not by length. */
#define TRIM_MAX_MHZ 2800
/* the target in table t, MHz: the tapped channel when it is in t, else t's middle; 0 above 2.8 GHz */
static uint32_t trim_target(int t)
{
    const chan_tab_t *T = &chans[t];
    uint32_t f = trim_tgt >= T->span.lo && trim_tgt <= T->span.hi ? trim_tgt : (uint32_t)(T->span.lo + T->span.hi) / 2;
    return f <= TRIM_MAX_MHZ ? f : 0;
}
/* the advice for a dip at dip_hz (best SWR swr) in the sweep on screen: one line at y, the detail under it.
 * edge: the dip is the first (-1) or last (1) point or two, so it may lie past the sweep. Returns the height. */
static int draw_trim(int y, uint32_t tgt, uint64_t dip_hz, float swr, int edge)
{
    char b[48], *p; int dir = 0;
    float dip = (float)dip_hz / (float)MHZ;
    if (!edge) {                             /* between the points: the bottom of a parabola through the best and its two neighbours */
        int k = (int)((dip_hz - sweep_cfg.start + step_hz() / 2) / step_hz());
        float l = swr_at(k - 1), m = swr_at(k), r = swr_at(k + 1), d = l - 2.0f * m + r;
        if (d > 1e-6f && d < 1e6f) { float o = 0.5f * (l - r) / d; if (o > 0.5f) o = 0.5f; if (o < -0.5f) o = -0.5f; dip += o * (float)step_hz() / (float)MHZ; }
    }
    float pct = (dip - (float)tgt) / (float)tgt * 100.0f;
    dt_text(14, y, &dt_font_small, C->muted, DT_LEFT, TR("ПІДРІЗКА (штир, диполь, GP; біквад приблизно)", "TRIM (whip, dipole, GP; biquad roughly)"));
    if (swr >= 3.0f) { dt_text(14, y + 16, &dt_font_body, C->para, DT_LEFT, TR("Немає провалу КСХ: порад немає.", "No SWR dip: no advice.")); return 36; }
    if (pct > 25.0f || pct < -25.0f) { dt_text(14, y + 16, &dt_font_body, C->para, DT_LEFT, TR("Провал далеко від цілі: інший діапазон?", "Dip far from the target: other band?")); return 36; }
    if (edge) { p = add(b, edge < 0 ? TR("КОРОТШЕ", "SHORTEN") : TR("ДОВШЕ", "LENGTHEN")); dir = edge; }
    else if (pct > -0.3f && pct < 0.3f) add(b, TR("В ЦІЛІ", "ON TARGET"));
    else { dir = pct < 0 ? -1 : 1; p = add(b, dir < 0 ? TR("КОРОТШЕ на ", "SHORTEN ") : TR("ДОВШЕ на ", "LENGTHEN "));
           p = dt_fmt_fixed(p, pct < 0 ? -pct : pct, 1); add(p, " %"); }
    txt(14, y + 15, &dt_font_big, dir ? C->mid : C->good, DT_LEFT, b);   /* SHORTEN / LENGTHEN: act (yellow), OK: green */
    p = add(b, TR("ціль ", "target ")); p = dt_fmt_uint(p, tgt); p = add(p, " " MDOT " ");
    p = add(p, edge ? TR("провал за краєм", "dip past the edge") : TR("провал ", "dip ")); if (!edge) { p = dt_fmt_uint(p, (uint32_t)(dip + 0.5f)); add(p, TR(" МГц", " MHz")); }
    txt(14, y + 41, &dt_font_small, C->muted, DT_LEFT, b);
    return 58;
}

#define ROW_Y (HERO_B + 24)
#define ROW_H 30
static void draw_check(void)
{
    res_t R; char b[64], *p; int row = 0, col = 0, row2 = 0, col2 = 0; float s, s2;
    find(&R);
    /* No antenna when most of the sweep reflects everything and nothing dips under 10:1, not only when every
     * point does: one stray point under |G| 0.999 turned an open port into a full screen of nonsense */
    if (isinf(R.swr) || (2 * R.full > sweep_cfg.points && R.swr >= 10.0f)) {   /* isinf: nothing measured at all (a NaN sweep) */ message(TR("Антени не видно", "No antenna"), TR("КСХ дуже високий. Перевірте роз'єм і діапазон.", "SWR is very high. Check connector, range.")); return; }
    hero(&R);
    dt_text(14, HERO_B + 5, &dt_font_small, C->muted, DT_LEFT, R.n ? TR("ДЕ ПРАЦЮЄ (КСХ до 2)", "WORKS (SWR up to 2)") : TR("НІДЕ НЕМАЄ КСХ до 2", "NOWHERE UNDER SWR 2"));
    int y = ROW_Y;
    for (int i = 0; i < R.n; i++, y += ROW_H) {
        dt_rect(0, y, 6, ROW_H - 2, swr_color(R.r[i].swr));
        range_str(b, &R.r[i]); txt(14, y + 2, &dt_font_big, C->text, DT_LEFT, b);
        swr_str(b, R.r[i].swr); txt(DT_W - 14, y + 2, &dt_font_big, swr_color(R.r[i].swr), DT_RIGHT, b);
        dt_hline(0, y + ROW_H - 2, DT_W, 1, C->rule);
    }
    if (!R.n) y += 4;
    uint16_t f = 0; const char (*nm)[2] = 0; s = INFINITY;
    for (int i = 0; i < NCHAN; i++) {
        uint16_t f2 = best_channel(chans[i].t, chans[i].rows, &row2, &col2, &s2);
        if (f2 && s2 < s) { f = f2; s = s2; row = row2; col = col2; nm = chans[i].names; }
    }
    if (f && s <= SWR_OK) {
        p = add(b, TR("Канал: ", "Channel: ")); channel_str(p, row, col, f, s, nm);
        txt(14, y + 3, &dt_font_big, C->accent_text, DT_LEFT, b); y += 29;
    }
    cpx g; gamma_at((int)((R.best - sweep_cfg.start + step_hz() / 2) / step_hz()), &g);
    float dr = 1.0f - g.re, d = dr * dr + g.im * g.im;
    if (d > 1e-9f) {
        float r = 50.0f * (1.0f - g.re * g.re - g.im * g.im) / d, x = 100.0f * g.im / d;
        p = add(b, TR("Z на найкращій: ", "Z at best: "));
        p = dt_fmt_fixed(p, r, 1); p = add(p, x < 0 ? " " MINUS " j" : " + j"); p = dt_fmt_fixed(p, x < 0 ? -x : x, 1); add(p, " " OHM);
        txt(14, y + 4, &dt_font_body, C->muted, DT_LEFT, b); y += 22;
    }
    if (R.swr < 1e6f) {                      /* how much goes into the antenna at the best frequency */
        p = add(b, TR("В антену: ", "Into the antenna: ")); p = power_str(p, R.swr, 1); add(p, TR(" на найкращій", " at best"));
        txt(14, y + 2, &dt_font_body, swr_color(R.swr), DT_LEFT, b); y += 20;
        if (pig_here()) {                    /* what the VTX gets into the antenna: the pigtail's loss too */
            uint32_t mhz = (uint32_t)(R.best / MHZ);
            if (mhz + 50 < pig.lo || mhz > pig.hi + 50u) {   /* the loss model is extrapolated beyond 50 MHz */
                p = add(b, TR("Пігтейл виміряно на ", "Pigtail measured on ")); p = dt_fmt_uint(p, pig.lo); p = add(p, "-"); p = dt_fmt_uint(p, pig.hi); add(p, TR(" МГц", " MHz"));
                txt(14, y + 2, &dt_font_body, C->warn, DT_LEFT, b);
            } else {
                float ghz = (float)(R.best / 1000) * 1e-6f, a = power_in(R.swr) * db_ratio(-pig_loss(ghz));
                p = add(b, TR("Через пігтейл: ", "Through the pigtail: ")); p = dt_fmt_uint(p, (uint32_t)(a * 100.0f + 0.5f)); p = add(p, " %");
                if (a > 0.001f) { p = add(p, " " MDOT " " MINUS); p = dt_fmt_fixed(p, -10.0f * log10f(a), 2); add(p, TR(" дБ", " dB")); }
                txt(14, y + 2, &dt_font_body, C->muted, DT_LEFT, b);
            }
            y += 20;
        }
    }
    {                                        /* trim advice: the table in this range up to 2.8 GHz nearest the dip */
        unsigned m = chan_fit(); uint32_t tg = 0, bd = UINT32_MAX, dm = (uint32_t)(R.best / MHZ);
        for (int i = 0; i < NCHAN; i++) {
            uint32_t t = m >> i & 1 ? trim_target(i) : 0, e;
            if (!t) continue;
            e = dm < chans[i].span.lo ? chans[i].span.lo - dm : dm > chans[i].span.hi ? dm - chans[i].span.hi : 0;
            if (e < bd) { bd = e; tg = t; }
        }
        int k = (int)((R.best - sweep_cfg.start + step_hz() / 2) / step_hz());
        float pc = tg ? ((float)dm - (float)tg) / (float)tg : 1.0f;   /* a dip far off (another band on All): no advice here */
        if (tg && pc < 0.25f && pc > -0.25f && y + 4 + 58 + 70 <= DT_KEYS_Y) y += 4 + draw_trim(y + 4, tg, R.best, R.swr, k < 2 ? -1 : k > sweep_cfg.points - 3 ? 1 : 0);
    }
    graph(&R, y + 8, DT_KEYS_Y - 22 - (y + 8));
}

/* the n best channels of a table, best first, each at least CH_SEP MHz from the ones already picked:
 * neighbours of the best sit in the same SWR dip and are no real second choice. Greedy: the lowest SWR
 * first, then the lowest SWR far enough from every pick (the same frequency in two bands is 0 apart). */
#define CH_SEP 37                            /* Raceband step: R-neighbours may both be picked */
typedef struct { uint16_t f; uint8_t r, c; float s; } pick_t;
static int best_n(const chan_tab_t *T, pick_t *p, int n)
{
    int k = 0;
    for (; k < n; k++) {
        pick_t b = { 0, 0, 0, INFINITY };
        for (int r = 0; r < T->rows; r++)
            for (int c = 0; c < 8; c++) {
                uint16_t f = T->t[r][c]; int i;
                if (!f) continue;
                for (i = 0; i < k && (f > p[i].f ? f - p[i].f : p[i].f - f) >= CH_SEP; i++) ;
                if (i < k) continue;             /* too close to a pick */
                float s = swr_f((uint64_t)f * 1000000u);
                if (s >= 0 && s < b.s) b = (pick_t){ f, (uint8_t)r, (uint8_t)c, s };
            }
        if (!b.f) break;
        p[k] = b;
    }
    return k;
}
/* the channel grid: 46 px rows, tighter when 7 rows would run under the keys */
#define CH_Y 86
static int ch_rh(int rows) { return rows * 46 + CH_Y + 4 <= DT_KEYS_Y ? 46 : (DT_KEYS_Y - CH_Y - 4) / rows; }
static void draw_chan(void)
{
    const chan_tab_t *T = &chans[chan_i];
    const uint16_t (*t)[8] = T->t;
    int rows = T->rows, rh = ch_rh(rows), ch = rh - 4; char b[48];
    pick_t P[3]; int np = best_n(T, P, 3);
    uint16_t best = np ? P[0].f : 0;
    if (auto_note) txt(14, 26, &dt_font_small, C->accent_text, DT_LEFT, auto_text());
    else dt_text(14, 26, &dt_font_small, C->muted, DT_LEFT, TR("НАЙКРАЩИЙ КАНАЛ", "BEST CHANNEL"));
    if (best) {
        char *q = b; channel_str(b, P[0].r, P[0].c, best, P[0].s, T->names); while (*q) q++;
        q = add(q, " " MDOT " "); power_str(q, P[0].s, 0);   /* into the antenna on the best channel */
        txt(14, 41, &dt_font_big, swr_color(P[0].s), DT_LEFT, b);
    }
    for (int c = 0; c < 8; c++) { dt_fmt_uint(b, (uint32_t)c + 1); txt(24 + c * 37 + 18, CH_Y - 17, &dt_font_small, C->muted, DT_CENTER, b); }
    for (int r = 0; r < rows; r++) {
        int y = CH_Y + r * rh;
        dt_text(6, y + 12, &dt_font_big, C->text, DT_LEFT, T->names ? T->names[r] : "");
        for (int c = 0; c < 8; c++) {
            int x = 24 + c * 37;
            if (!t[r][c]) continue;
            float v = swr_f((uint64_t)t[r][c] * 1000000u);
            dt_color_t fill = v < 0 ? C->panel : swr_color(v);
            dt_rect(x, y, 35, ch, v >= 0 && v <= SWR_OK ? fill : C->panel);
            dt_rect(x, y + ch - 4, 35, 4, fill);
            if (t[r][c] == best) dt_frame(x, y, 35, ch, 2, C->strong);
            if (t[r][c] == trim_tgt && trim_target(chan_i) == trim_tgt) dt_rect(x, y - 3, 35, 2, C->accent_text);   /* the trim target */
            else for (int i = 1; i < np; i++) if (t[r][c] == P[i].f) dt_frame(x, y, 35, ch, 1, C->strong);
            dt_color_t ink = v >= 0 && v <= SWR_OK ? C->bg : C->muted;
            dt_fmt_uint(b, t[r][c]); txt(x + 18, y + 4, &dt_font_small, ink, DT_CENTER, b);
            if (v >= 0) { if (v < 9.95f) dt_fmt_fixed(b, v, 1); else add(b, ">10"); txt(x + 18, y + (ch < 42 ? 18 : 20), &dt_font_small, ink, DT_CENTER, b); }
        }
    }
    /* the colour legend under the grid when there is room (not under 7 rows); the 2nd and 3rd best are only
     * framed in the grid: their line went for the bigger keys */
    int y = CH_Y + rows * rh + 8;
    if (y + 17 <= DT_KEYS_Y)
        dt_text(14, y, &dt_font_body, C->para, DT_LEFT, TR("Зелений: КСХ до 1.5. Жовтий: до 2.", "Green: SWR to 1.5. Yellow: to 2."));
    uint32_t tg = trim_target(chan_i);
    if (tg && y + 26 + 58 + 17 <= DT_KEYS_Y) {   /* the dip of this sweep; tap a channel to aim at it */
        int n = sweep_cfg.points, k = 0; float bs = INFINITY;
        for (int i = 0; i < n; i++) { float v = swr_at(i); if (v >= 1.0f && v < bs) { bs = v; k = i; } }
        y += 26 + draw_trim(y + 26, tg, sweep_cfg.start + (uint64_t)k * step_hz(), bs, k < 2 ? -1 : k > n - 3 ? 1 : 0);
        dt_text(14, y, &dt_font_small, C->muted, DT_LEFT, TR("Торкніться каналу, щоб зробити його ціллю.", "Tap a channel to make it the target."));
    }
}

/* Cable loss (PORT 1, far end open) and Loss / Gain (PORT 1 to PORT 2): each in its own file */
#include "dt_cable.inc"
#include "dt_loss.inc"

/* digits 3 x 4 under the two fields */
#define PAD_X 8
#define PAD_Y 160
#define PAD_W 101                            /* cell pitch */
#define PAD_H 60                             /* 4 x 60 ends at DT_KEYS_Y */
#define FIELD_Y 26
#define FIELD_H 54
static const char *const pad[12] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "<", "0", "OK" };
static void draw_edit(void)
{
    char b[24];
    for (int i = 0; i < 2; i++) {
        int y = FIELD_Y + i * FIELD_H, on = i == edit_field;
        uint16_t v = i ? edit.hi : edit.lo;
        if (on) { dt_rect(0, y, DT_W, FIELD_H - 4, C->panel); dt_rect(0, y, 6, FIELD_H - 4, C->accent_text); }
        dt_text(14, y + 14, &dt_font_big, on ? C->accent_text : C->text, DT_LEFT, i ? TR("Кінець", "Stop") : TR("Початок", "Start"));
        if (v) { dt_fmt_uint(b, v); txt(DT_W - 70, y + 6, &dt_font_title, on ? C->accent_text : C->text, DT_RIGHT, b); }
        else dt_rect(DT_W - 86, y + 31, 16, 3, on ? C->accent_text : C->text);   /* "_": the title font has no '_' (it drew nothing) */
        dt_text(DT_W - 12, y + 18, &dt_font_body, C->muted, DT_RIGHT, TR("МГц", "MHz"));
    }
    dt_text(DT_W / 2, 140, &dt_font_body, edit_bad ? C->warn : C->muted, DT_CENTER,
            TR("50 - 6300 МГц, різниця від 10", "50 - 6300 MHz, at least 10 apart"));
    for (int i = 0; i < 12; i++) {
        int x = PAD_X + i % 3 * PAD_W, y = PAD_Y + i / 3 * PAD_H;
        if (i == 11) dt_rect(x + 2, y + 2, PAD_W - 4, PAD_H - 4, C->accent_text);
        dt_frame(x + 2, y + 2, PAD_W - 4, PAD_H - 4, i == edit_key ? 3 : 1, i == edit_key ? C->strong : C->border);
        dt_text(x + PAD_W / 2, y + 18, &dt_font_big, i == 11 ? C->panel : C->text, DT_CENTER, pad[i]);
    }
}

static void draw_about(void)
{
    char b[48];
    dt_text(14, 36, &dt_font_big, C->accent_text, DT_LEFT, "BELFPV_VNA64");
    dt_text(14, 66, &dt_font_body, C->text, DT_LEFT, TR("Прошивка для LiteVNA 64", "Firmware for the LiteVNA 64"));
    add(add(b, TR("Версія: ", "Version: ")), GIT_VERSION); txt(14, 88, &dt_font_body, C->muted, DT_LEFT, b);
    add(add(b, TR("Зібрано: ", "Built: ")), __DATE__); txt(14, 108, &dt_font_body, C->muted, DT_LEFT, b);
    dt_hline(14, 138, DT_W - 28, 1, C->rule);
    dt_text(14, 150, &dt_font_small, C->muted, DT_LEFT, TR("САЙТ", "WEBSITE"));
    dt_text(14, 168, &dt_font_body, C->text, DT_LEFT, "github.com/AvToDj84/BELFPV_VNA64");
    dt_text(14, 200, &dt_font_small, C->muted, DT_LEFT, TR("НА ОСНОВІ", "BASED ON"));
    dt_text(14, 218, &dt_font_body, C->text, DT_LEFT, "MafiaVNA64 " MDOT " BUSHA");
    dt_text(14, 238, &dt_font_body, C->text, DT_LEFT, "AetherVNA " MDOT " AetherSDR");
    dt_text(14, 258, &dt_font_body, C->text, DT_LEFT, "DipStick " MDOT " HamRadioDude");
    dt_text(14, 284, &dt_font_small, C->muted, DT_LEFT, TR("ЛІЦЕНЗІЯ", "LICENSE"));
    dt_text(14, 302, &dt_font_body, C->text, DT_LEFT, TR("GNU GPL 3.0 або новіша", "GNU GPL 3.0 or later"));
    dt_text(14, 320, &dt_font_body, C->para, DT_LEFT, TR("Без жодних гарантій.", "No warranty."));
    {                                        /* the QR code of the project page: a white tile with a 2-module margin */
        const dt_qr_t *q = &dt_qr_site; int s = 3, side = (q->n + 4) * s, x = DT_W - 14 - side, y = 284;   /* beside the licence */
        dt_rect(x, y, side, side, DT_RGB(255, 255, 255));
        dt_bits(x + 2 * s, y + 2 * s, q->bits, q->n, q->stride, s, DT_RGB(0, 0, 0));
    }
}

static void draw_extra(void)
{
    if (view == V_ABOUT) { draw_about(); return; }
    if (view == V_EDIT) { draw_edit(); return; }
    if (!live(view)) return;
    if (view == V_AUTO) { draw_auto(); return; }
    if (!cal_ok()) { if (auto_note) txt(DT_W / 2, 150, &dt_font_small, C->accent_text, DT_CENTER, auto_text()); message(TR("Спочатку калібрування", "Calibrate first"), TR("Натисніть КАЛ або тримайте вправо", "Press CAL or hold right")); return; }
    if (!have) { message(TR("Вимірюю...", "Sweeping..."), ""); return; }
    if (view == V_CHECK) draw_check(); else if (view == V_CABLE) draw_cable(); else if (view == V_LOSS) draw_loss(); else draw_chan();
}

/* The screens are 320 x 480 portrait, the panel is driven 480 x 320. PORT 1
 * is on the landscape left edge, which is the portrait top. Each strip is
 * turned in software, so the panel setup stays as AetherVNA has it. */
static uint16_t *rot;
static void flush(int y, int h, const uint16_t *buf)
{
    for (int ly = 0; ly < DT_W; ly++)
        for (int i = 0; i < h; i++) {
            uint16_t c = buf[i * DT_W + (DT_W - 1 - ly)];
            rot[ly * h + i] = (uint16_t)((c << 8) | (c >> 8));
        }
    lcd_blit(y, 0, h, DT_W, rot);
    service();                           /* watchdog and USB: a redraw is long */
}

/* Display list, model and strips all live in the ADC buffer: drawing only ever
 * happens between captures, and there is no spare RAM for them. */
static void render(void)
{
    uint8_t *p = (uint8_t *)(((uintptr_t)adc_buf + 3) & ~(uintptr_t)3);
    uint8_t *end = (uint8_t *)adc_buf + 4 * (SEG_N + 300) * sizeof(uint16_t);
    dt_gfx_set_memory(p, DT_GFX_MEMORY); p += DT_GFX_MEMORY;
    dt_model_t *M = (dt_model_t *)p; p += (sizeof *M + 3) & ~3u;
    int rows = (int)((end - p) / (DT_W * 2 * sizeof(uint16_t)));
    uint16_t *strip = (uint16_t *)p; rot = strip + DT_W * rows;
    model(M);
    dt_screen_build(M);
    draw_extra();
    dt_gfx_render(0, DT_H, strip, DT_W * rows, flush);
}

void dt_redraw(void) { dirty = 0; render(); }
void dt_mirror(int measurement)
{
    uint8_t v = view;
    if (measurement && !live(v)) view = V_CHECK;    /* drawn for the console only: the panel stays */
    render();
    view = v;
}

/* `remote data`: every point of the sweep behind the screen, corrected as the screens correct it.
 * "data <start Hz> <stop Hz> <points> <calibrated 0|1>", the reflection "re im" per point, "end".
 * "no data": no whole sweep yet, or the calibration wizard holds the sweep. */
void dt_data(void)
{
    if (!have || !sweep_running) { con_puts("no data\r\n"); return; }
    con_puts("data "); con_udec((uint32_t)(sweep_cfg.start / 1000)); con_puts("000 ");
    con_udec((uint32_t)(sweep_cfg.stop / 1000)); con_puts("000 "); con_udec(sweep_cfg.points);
    con_puts(cal_covers(sweep_cfg.start, sweep_cfg.stop) ? " 1\r\n" : " 0\r\n");
    for (int i = 0; i < sweep_cfg.points; i++) {
        cpx g; gamma_at(i, &g);
        for (int k = 0; k < 2; k++) {
            float v = k ? g.im : g.re;
            if (v < 0) { con_putc('-'); v = -v; }
            con_float(v, 5); con_puts(k ? "\r\n" : " ");
        }
        service();
    }
    con_puts("end\r\n");
}

void dt_poll(void)
{
    if (!active) return;
    batt_tick();
    if (usb_linked() != usb_was) { usb_was = (uint8_t)usb_linked(); dirty = 1; }
    if (sweep_count != seen) {
        seen = sweep_count; have = 1;
        if (live(view)) dirty = 1;
        if (live(view)) cal_check();
        if (view == V_AUTO && auto_state == AUTO_SCAN) auto_sweep_done();
        else if (view == V_AUTO && auto_state == AUTO_NOCAL && cal_ok()) auto_start();   /* back from calibrating the band: search again */
    }
    if (dirty) { dirty = 0; render(); }
}

/* ---------- calibration wizard: OPEN, SHORT, LOAD on port 1, then THRU (PORT 1 to PORT 2, optional) ----------
 * The THRU step after the pattern of DipStick 3c180cd / 0162c11: after LOAD the port 1 calibration is solved
 * (usable as before), then THRU may be measured or skipped. Opened from Loss / Gain on a range whose port 1
 * calibration is in memory without THRU, the wizard starts on the THRU step and BACK returns there. */
static void cal_sweep(void)
{
    uint64_t lo, hi; int n;
    mhz_t r = range_of(cal_slot);
    lo = r.lo ? (uint64_t)r.lo * MHZ : FREQ_MIN; hi = (uint64_t)r.hi * MHZ; n = r.hi - r.lo > 1400 ? 401 : 201;
    set_sweep(lo, hi, n);
}
static void cal_open_wizard(void)
{
    cal_slot = (uint8_t)range_target(cal_from);
    cal_step = cal_done = cal_warn = cal_busy = cal_thru_only = 0;
    cal_sweep();
    if (cal_from == V_LOSS && cal_valid() && (cal_have & 7) == 7 && !cal_thru()) {   /* this very sweep, port 1 only */
        cal_step = 3; cal_done = 7; cal_thru_only = 1;
    }
    view = V_CAL; dirty = 1;
    sweep_running = 0;                     /* an old calibration stays until MEASURE */
}

/* CAL goes straight to the wizard, on the range of the screen it was pressed on */
static void cal_pick(void)
{
    cal_from = live(view) ? view : V_MENU;
    cal_open_wizard();
}

/* Is the part in this step clearly the wrong one? 0 no, else what it reads like
 * (1 open, 2 short). Compares raw readings with the steps already measured.
 * (5, the OPEN and SHORT steps read alike, is found by cal_advance from the solved calibration.) */
static int part_check(int step)
{
    float os = 0, size = 0, lo = 0, ls = 0;
    if (step == 0) return 0;
    for (int i = 0; i < sweep_cfg.points; i++) {
        cpx o, s, l, t;
        if (cal_std_get(CAL_OPEN, i, &o, &t) || cal_std_get(CAL_SHORT, i, &s, &t)) return 0;
        os += c_abs(c_sub(s, o));
        float mo = c_abs(o), ms = c_abs(s);
        size += mo > ms ? mo : ms;
        if (step == 2) {
            if (cal_std_get(CAL_LOAD, i, &l, &t)) return 0;
            lo += c_abs(c_sub(l, o)); ls += c_abs(c_sub(l, s));
        }
    }
    if (step == 1) return os < 0.15f * size ? 1 : 0;
    return lo < 0.25f * os ? 1 : ls < 0.25f * os ? 2 : 0;
}
/* The solved source match |e11| is 1 or more on most points: the same part was on PORT 1 at the OPEN
 * and SHORT steps (a real bridge keeps it well under 1, whatever the kit). The SHORT step warns, but
 * IGNORE went on, and such a calibration reads every load near SWR 1.00. */
static int open_short_alike(void)
{
    int bad = 0; cpx t[6];
    for (int i = 0; i < sweep_cfg.points; i++) if (!cal_terms_get(i, t) && c_abs2(t[1]) >= 1.0f) bad++;
    return 2 * bad > sweep_cfg.points;
}
/* OPEN and SHORT read alike on part of the range only (a SHORT whose pin no longer makes contact at
 * 5-6 GHz): the solved |e11| is 0.6 or more there. This LiteVNA's bridge gives 0.3-0.4 with good parts;
 * a SHORT that drifts away from 180 deg gives 0.7 and up. 1: at 3 or more points, cal_sb_lo..hi set. */
static int short_bad(void)
{
    int lo = -1, hi = 0, n = 0; cpx t[6];
    for (int i = 0; i < sweep_cfg.points; i++)
        if (!cal_terms_get(i, t) && c_abs2(t[1]) >= 0.36f) { if (lo < 0) lo = i; hi = i; n++; }
    if (n < 3) return 0;
    cal_sb_lo = (uint16_t)lo; cal_sb_hi = (uint16_t)hi;
    return 1;
}
static void cal_finish(void)
{
    saved_cfg = sweep_cfg;                 /* the VNA screen returns on the calibrated range */
    view = V_CALDONE; sel = 0; save_state = 0; cal_bad = 0; dirty = 1;
}
static void cal_advance(void)
{
    cal_warn = 0; cal_done |= 1u << cal_step; dirty = 1;
    if (cal_step < 2) { cal_step++; return; }
    if (cal_step == 2) {
        if (cal_solve1()) { cal_step = cal_done = 0; return; }  /* unusable readings: start over */
        if (open_short_alike()) { cal_reset(); cal_done = 0; cal_warn = 5; return; }   /* nothing kept: REDO OPEN or BACK */
        if (short_bad()) { cal_warn = 6; return; }   /* kept and in use: IGNORE goes on, REDO SHORT measures it again */
        cal_step = 3; return;              /* port 1 is done and in use; THRU is offered */
    }
    cal_finish();
}
/* Does PORT 2 hear the THRU? Nothing kept when, at most points, it reads 30 dB under port 1's reflection
 * tracking (DipStick 3c180cd). Raw (open - short) / 2 stands in for that term: the solved terms are gone
 * until the next solve. 1: no cable. */
static int thru_missing(void)
{
    int quiet = 0, n = sweep_cfg.points;
    for (int i = 0; i < n; i++) {
        cpx o, s, t11, t21, l, iso;
        if (cal_std_get(CAL_OPEN, i, &o, &t11) || cal_std_get(CAL_SHORT, i, &s, &t11)
            || cal_std_get(CAL_LOAD, i, &l, &iso) || cal_std_get(CAL_THRU, i, &t11, &t21)) return 0;
        if (c_abs2(c_sub(t21, iso)) * 1000.0f < 0.25f * c_abs2(c_sub(o, s))) quiet++;
    }
    return 2 * quiet > n;
}
/* THRU measured: solve the full model, or forget the THRU and keep port 1 as it was */
static void cal_thru_done(float tmv, int had_t)
{
    float x;
    if (had_t && cal_temp_get(&x)) cal_temp_set(tmv);   /* a recalled calibration's temperature, which cal_measure dropped */
    cal_warn = (uint8_t)thru_missing();
    if (!cal_warn && cal_solve() == 0) { cal_advance(); return; }
    cal_have &= (uint8_t)~(1u << CAL_THRU); /* not kept: the port 1 terms again, S21 raw */
    cal_solve1();
    cal_warn = 1;
}
static void cal_do_measure(void)
{
    static const uint8_t part[4] = { CAL_OPEN, CAL_SHORT, CAL_LOAD, CAL_THRU };
    if (cal_step == 0) cal_reset();
    cal_sweep();
    float tmv = 0; int had_t = 0;
    if (cal_step == 3) {                   /* THRU joins the port 1 calibration of this very sweep */
        if (!cal_valid() || (cal_have & 7) != 7) { cal_step = cal_done = cal_warn = cal_thru_only = 0; dirty = 1; return; }
        had_t = cal_temp_get(&tmv) == 0;
    }
    cal_warn = 0; cal_busy = 1; render();  /* show "measuring" first */
    int r = cal_measure(part[cal_step]);
    cal_busy = 0; dirty = 1;
    if (r) {                               /* no clock: stay on the step */
        if (cal_step == 3) { cal_solve1(); if (had_t) cal_temp_set(tmv); }   /* cal_measure dropped the terms: port 1 back */
        return;
    }
    if (cal_step == 3) { cal_thru_done(tmv, had_t); return; }
    cal_warn = (uint8_t)part_check(cal_step);
    if (!cal_warn) cal_advance();
}
static void cal_redo_short(void)              /* 6: OPEN and SHORT alike on part of the range */
{
    cal_step = 1; cal_done = 1; cal_warn = 0; dirty = 1;
}
static void cal_redo_open(void)               /* OPEN and SHORT read alike: start again from the OPEN */
{
    cal_step = cal_done = cal_warn = 0; dirty = 1;
}
static void cal_back(void)
{
    if (cal_warn == 6) { cal_redo_short(); return; }
    int out = cal_step == 0 || cal_warn == 5;  /* 5: the readings are gone, leave (the saved calibration comes back) */
    dirty = 1; cal_warn = 0;
    if (cal_step == 3) { if (cal_thru_only) go(cal_from); else cal_finish(); return; }   /* BACK / SKIP: port 1 only */
    if (out) { go(cal_from); return; }
    cal_step--; cal_done &= (uint8_t)~(1u << cal_step);
}

/* ---------- ranges ---------- */
static void edit_open(int i)
{
    edit_i = (uint8_t)i; edit_field = 0; edit_key = 0; edit_fresh = 1; edit_bad = 0;
    edit = custom[i].hi ? custom[i] : (mhz_t){ 0, 0 };
    view = V_EDIT; dirty = 1;
}
static void edit_select(int f) { edit_field = (uint8_t)f; edit_fresh = 1; dirty = 1; }
static void edit_press(int key)
{
    uint16_t *v = edit_field ? &edit.hi : &edit.lo;
    dirty = 1; edit_bad = 0;
    if (key == 11) {                         /* OK: start goes on to stop, stop saves */
        int lo_ok = edit.lo >= 50 && edit.lo <= 6290;
        if (!edit_field && lo_ok) { edit_select(1); return; }
        if (!lo_ok) { edit_select(0); edit_bad = 1; return; }
        if (edit.hi < edit.lo + 10 || edit.hi > 6300) { edit_bad = 1; edit_fresh = 1; return; }
        custom[edit_i] = edit; range_i = (uint8_t)(NPRE + edit_i); keep_save(); go(V_CHECK);
        return;
    }
    if (key == 9) { *v /= 10; edit_fresh = 0; return; }
    int d = key == 10 ? 0 : key + 1, n = (edit_fresh ? 0 : *v) * 10 + d;   /* first digit replaces */
    if (n <= 9999) { *v = (uint16_t)n; edit_fresh = 0; }
}
static void next_range(int d)                /* skips the custom ones not set */
{
    int i = range_i;
    do i = (i + d + NR) % NR; while (i >= NPRE && !custom[i - NPRE].hi);
    range_i = (uint8_t)i; keep_save(); go(view == V_CABLE || view == V_LOSS ? view : V_CHECK);
}
/* ---------- one-press Auto: which FPV band is this antenna for? ----------
 * Sweeps "All frequencies" when it is calibrated (one coarse sweep, enough to find the band), else every
 * calibrated FPV preset (50-1000 MHz, 1.0-2.0, 2.0-4.2, 4.9-6.3 GHz) one after the other. The deepest dip under SWR 3
 * picks the range, which is kept as if chosen by hand; its channel table opens, or Antenna Check when
 * no table fits. A second dip under SWR 2 in another band (a dual-band antenna) is named. Nothing changes
 * when Auto finds no dip or is cancelled. */
#define AUTO_FPV 1                           /* the first preset Auto searches: 50-1000 MHz (ELRS 868/915) */
static uint8_t auto_list[NPRE], auto_n, auto_k, auto_orig, auto_also;
static float auto_s[NPRE]; static uint16_t auto_f[NPRE];  /* per preset: the lowest SWR seen and its MHz */
static void auto_next(void);
static void auto_start(void)
{
    auto_orig = range_i; auto_n = auto_k = 0; auto_note = 0;
    for (int k = 0; k < NPRE; k++) { auto_s[k] = 3.0f; auto_f[k] = 0; }
    if (range_cal(0)) auto_list[auto_n++] = 0;
    else for (int k = AUTO_FPV; k < NPRE; k++) if (range_cal(k)) auto_list[auto_n++] = (uint8_t)k;
    auto_state = auto_n ? AUTO_SCAN : AUTO_NONE;
    if (auto_n) auto_next(); else go(V_AUTO);
}
static void auto_cancel(void)
{
    if (auto_state) range_i = auto_orig;     /* only a finished Auto keeps its range */
    auto_state = 0; go(V_MENU);
}
static void auto_finish(void)
{
    int b = -1; float bs = 3.0f, as = 2.0f;
    for (int k = AUTO_FPV; k < NPRE; k++) if (auto_f[k] && auto_s[k] < bs) { bs = auto_s[k]; b = k; }
    if (b < 0) { range_i = auto_orig; auto_state = AUTO_NODIP; go(V_AUTO); return; }
    auto_also = 0;
    for (int k = AUTO_FPV; k < NPRE; k++) if (k != b && auto_f[k] && auto_s[k] < as) { as = auto_s[k]; auto_also = (uint8_t)k; }
    range_i = (uint8_t)b;
    if (!range_cal(b)) { auto_state = AUTO_NOCAL; go(V_AUTO); return; }   /* found on All frequencies, its own range not calibrated */
    auto_state = 0; auto_note = 1; keep_save();
    chan_pick(auto_f[b]);
    go(chan_fit() ? V_CHAN : V_CHECK);
}
static void auto_next(void)
{
    if (auto_k < auto_n) { range_i = auto_list[auto_k++]; go(V_AUTO); return; }
    auto_finish();
}
static void auto_sweep_done(void)            /* a whole sweep of the range being searched */
{
    uint64_t lo, hi; int n;
    want(V_AUTO, &lo, &hi, &n);
    if (sweep_cfg.start == lo && sweep_cfg.stop == hi && cal_covers(lo, hi))
        for (int i = 0; i < sweep_cfg.points; i++) {
            float v = swr_at(i);
            if (!(v >= 1.0f && v < 3.0f)) continue;
            uint32_t f = (uint32_t)(freq_at(i) / MHZ);
            for (int k = AUTO_FPV; k < NPRE; k++)
                if (f >= preset[k].lo && f <= preset[k].hi && v < auto_s[k]) { auto_s[k] = v; auto_f[k] = (uint16_t)f; }
        }
    auto_next();
}
/* "AUTO 5.8 GHz · DIP 5790 · ALSO 2410", shown on the screen Auto opened */
static const char *auto_text(void)
{
    static char b[64];
    char *p = add(b, TR("АВТО ", "AUTO ")); p = add(p, view == V_CHAN ? chan_name() : range_name(range_i));
    p = add(p, TR(" " MDOT " ПРОВАЛ ", " " MDOT " DIP ")); p = dt_fmt_uint(p, auto_f[range_i]);
    if (auto_also) { p = add(p, TR(" " MDOT " ЩЕ ", " " MDOT " ALSO ")); dt_fmt_uint(p, auto_f[auto_also]); }
    return b;
}
static void draw_auto(void)
{
    char b[64], *p;
    if (auto_state == AUTO_SCAN) {
        p = add(b, TR("Діапазон ", "Range ")); p = dt_fmt_uint(p, auto_k); p = add(p, TR(" з ", " of ")); dt_fmt_uint(p, auto_n);
        dt_text(DT_W / 2, 190, &dt_font_big, C->strong, DT_CENTER, TR("Шукаю діапазон...", "Finding the band..."));
        txt(DT_W / 2, 222, &dt_font_body, C->para, DT_CENTER, b);
    } else if (auto_state == AUTO_NOCAL) {
        p = add(b, TR("Провал на ", "Dip at ")); p = dt_fmt_uint(p, auto_f[range_i]); add(p, TR(" МГц", " MHz"));
        txt(DT_W / 2, 190, &dt_font_big, C->warn, DT_CENTER, b);
        p = add(b, TR("Спершу калібруйте ", "Calibrate ")); p = add(p, range_name(range_i)); add(p, TR("", " first"));
        txt(DT_W / 2, 222, &dt_font_body, C->para, DT_CENTER, b);
    } else if (auto_state == AUTO_NODIP) {
        message(TR("Провалу немає", "No dip found"), TR("КСХ ніде не нижче 3. Перевірте антену.", "SWR nowhere under 3. Check the antenna."));
    } else {
        message(TR("Немає калібрування", "Nothing calibrated"), TR("Калібруйте All або діапазон FPV.", "Calibrate All, or an FPV range."));
    }
}

/* ---------- input ---------- */
static int items(void) { return view == V_MENU ? 9 : view == V_RANGES ? NR : view == V_SET ? 3 : view == V_CALDONE ? 3 : view == V_SAVEASK ? 2 : 0; }
/* the calibration and its sweep go to the slot with the range's number (the same slots 0-6 as SAVE and RECALL on the VNA
 * screen), so every range keeps its calibration; opening a range recalls the one it needs */
static void save_calibration(void)
{
    uint64_t cs, ce; int cn;
    if (cal_range(&cs, &ce, &cn)) { save_state = 2; return; }
    set_sweep(cs, ce, cn);                   /* the slot keeps the calibration of the current sweep */
    save_state = store_save(cal_slot) ? 2 : 1;
    saved_slot = cal_slot;
    keep_save();
}
static void open_item(void)
{
    switch (view) {
    case V_MENU:
        if (sel == 0) auto_start();
        else if (sel == 1) go(V_CHECK);
        else if (sel == 2) { go(V_RANGES); sel = range_i; }
        else if (sel == 3) { chan_auto(); go(V_CHAN); }
        else if (sel == 4) go(V_CABLE);
        else if (sel == 5) go(V_LOSS);
        else if (sel == 6) cal_pick();
        else if (sel == 7) go(V_SET);
        else stop_dt();
        return;
    case V_RANGES:
        if (sel >= NPRE && !custom[sel - NPRE].hi) edit_open(sel - NPRE);
        else { range_i = sel; keep_save(); go(V_CHECK); }
        return;
    case V_CALDONE:
        if (sel == 0) go(cal_from); else if (sel == 2) go(V_MENU); else { view = V_SAVEASK; sel = 0; dirty = 1; }
        return;
    case V_SAVEASK:
        if (sel) save_calibration();
        view = V_CALDONE; sel = 1; dirty = 1; return;
    case V_SET:
        if (sel == 0) { dt_en ^= 1; keep_save(); }
        else if (sel == 2) view = V_ABOUT;
        dirty = 1; return;
    }
}

void dt_jog(int dir, int held)
{
    auto_note = 0; pig_msg = 0;
    if (view == V_AUTO) {                     /* hold right: CAL when the band is not calibrated; else back */
        if (!held) return;
        if (dir > 0 && auto_state == AUTO_NOCAL) cal_pick(); else auto_cancel();
        return;
    }
    if (view == V_CAL) {
        if (held) { if (dir < 0) cal_back(); else if (cal_warn == 5) cal_redo_open(); else if (cal_warn == 6) cal_redo_short(); else cal_do_measure(); }
        else if (cal_warn == 6 && dir > 0) { cal_warn = 0; cal_step = 3; dirty = 1; }   /* IGNORE: keep it, THRU is offered */
        else if (cal_warn && cal_warn != 5 && dir > 0 && cal_step < 3) cal_advance();   /* IGNORE (never on THRU, never on 5) */
    } else if (view == V_EDIT) {              /* turn: pick a key, hold right: press it, hold left: cancel */
        if (!held) { edit_key = (uint8_t)((edit_key + dir + 12) % 12); dirty = 1; }
        else if (dir > 0) edit_press(edit_key);
        else go(V_MENU);
    } else if (live(view)) {
        if (held) { if (dir > 0) cal_pick(); else go(V_MENU); }
        else if (view == V_CHAN) chan_step(dir);
        else next_range(dir);
    } else if (view == V_ABOUT) {             /* hold left: the menu */
        if (held && dir < 0) go(V_MENU);
    } else if (!held) { sel = (uint8_t)((sel + dir + items()) % items()); dirty = 1; }
    else if (dir > 0) open_item();
    else go(V_MENU);
}

/* which soft key is under x: the same geometry that draws them */
static int key_at(int x)
{
    dt_model_t *M = (dt_model_t *)(((uintptr_t)adc_buf + 3) & ~(uintptr_t)3);
    model(M);
    return dt_key_at(M, x);
}
static void key_press(int k)
{
    auto_note = 0; pig_msg = 0;
    switch (view) {
    case V_AUTO:
        if (k == 0 && auto_state == AUTO_NOCAL) cal_pick(); else auto_cancel();
        return;
    case V_CAL:
        if (k == 0) cal_back(); else if (cal_warn == 5) cal_redo_open();
        else if (cal_warn == 6) { if (k == 1) { cal_warn = 0; cal_step = 3; dirty = 1; } else cal_redo_short(); }
        else if (k == 1 && cal_warn && cal_step < 3) cal_advance(); else cal_do_measure();
        return;
    case V_EDIT: go(V_MENU); return;
    case V_ABOUT: go(V_SET); sel = 2; return;
    case V_CHAN:
        if (k < 2) chan_step(k ? 1 : -1); else if (k == 2) cal_pick(); else go(V_MENU);
        return;
    case V_CABLE:
        if (k == 2) { if (pig.on) { pig.on = 0; pig_msg = 4; } else pig_take(); dirty = 1; return; }
        if (k == 3) k++;                     /* MENU */
        /* fall through */
    case V_LOSS:
        if (k < 2) next_range(k ? 1 : -1); else if (k == 2) cal_pick(); else go(V_MENU);
        return;
    case V_CHECK:
        if (k < 2) { next_range(k ? 1 : -1); return; }
        if (range_i >= NPRE) { if (k == 2) { edit_open(range_i - NPRE); return; } k--; }
        if (k == 2) cal_pick(); else go(V_MENU);
        return;
    default: go(V_MENU); return;             /* BACK */
    }
}

void dt_tap(int lx, int ly)
{
    auto_note = 0; pig_msg = 0; dirty = 1;
    int x = DT_W - 1 - ly, y = lx;           /* inverse of flush() */
    if (y >= DT_KEYS_Y) {
        int k = key_at(x);
        if (k >= 0) { key_press(k); return; }
        if (view != V_MENU && view != V_CALDONE && view != V_SAVEASK) return;   /* no keys: the list runs to the bottom */
    }
    if (view == V_CABLE) {                   /* the cable length block: next velocity factor */
        if (cal_ok() && have && cab_vf_y && y >= cab_vf_y - 6 && y < cab_vf_y + 62) cable_vf_next();
        return;
    }
    if (view == V_CAL || view == V_CHECK) return;
    if (view == V_EDIT) {
        if (y >= FIELD_Y && y < FIELD_Y + 2 * FIELD_H) edit_select((y - FIELD_Y) / FIELD_H);
        else if (y >= PAD_Y && y < PAD_Y + 4 * PAD_H && x >= PAD_X && x < PAD_X + 3 * PAD_W) {
            edit_key = (uint8_t)((y - PAD_Y) / PAD_H * 3 + (x - PAD_X) / PAD_W); edit_press(edit_key);
        }
        return;
    }
    if (view == V_CHAN) {                    /* a tapped channel becomes the trim target; again: the middle */
        const chan_tab_t *T = &chans[chan_i];
        int r = (y - CH_Y) / ch_rh(T->rows), c = (x - 24) / 37;
        if (y >= CH_Y && x >= 24 && r < T->rows && c < 8 && T->t[r][c] && T->t[r][c] <= TRIM_MAX_MHZ) {
            trim_tgt = trim_tgt == T->t[r][c] ? 0 : T->t[r][c]; dirty = 1;
        }
        return;
    }
    int n = items();
    if (!n) return;
    int rh = view == V_RANGES ? DT_LIST_ROW_H : DT_MENU_ROW_H;
    int head = view == V_MENU ? DT_HEAD_H : 0;   /* the same geometry that draws them */
    int bot = view == V_RANGES || view == V_SET ? DT_KEYS_Y : DT_H;   /* the lists with a BACK key */
    if (n * rh + head > bot - DT_STATUS_H) rh = (bot - DT_STATUS_H - head) / n;
    int at = y - DT_STATUS_H;
    if (at < 0) return;
    int i = at < rh + head ? 0 : (at - head) / rh;
    if (i >= n) return;
    sel = (uint8_t)i; open_item();
}

/* newlib's math wrappers drag in errno, stdio and malloc: call the kernels. */
float __ieee754_log10f(float);
float __ieee754_atan2f(float, float);
float log10f(float x) { return __ieee754_log10f(x); }
float atan2f(float y, float x) { return __ieee754_atan2f(y, x); }
