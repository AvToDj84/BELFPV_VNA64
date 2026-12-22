/* Modified 2026-12 for BELFPV_VNA64 (github.com/AvToDj84/BELFPV_VNA64). */
/* Loss / Gain: what gets from PORT 1 to PORT 2 (SMA attenuators, filters, pigtails), as corrected S21 in dB
 * over the chosen range. Included by dt_port.c.
 * Ideas from DipStick by HamRadioDude (GPL-3.0-or-later): commit 3c180cd (the PORT 2 screens need the THRU
 * step, "Needs the THRU step"), 8c86306 (a loss past what the unit can tell is said in words, not as a number).
 * The code is our own: AetherVNA's error terms, MafiaVNA's ranges and FPV channel tables, no ham bands.
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* Drawn once a sweep: built for size, not speed (the flash is nearly full). */
#define LOSS_SMALL __attribute__((noinline, optimize("Os")))

/* Corrected S21 at point i: AetherVNA's terms interpolated to its frequency (terms_at, as for S11), then
 * (S21m - e30) / e10e32, times (1 - e11 S11) when cal_enhanced (the same sum as cal_apply in vna.c).
 * Returns 0 (and the raw ratio) when no calibration serves the point. */
LOSS_SMALL static int s21_at(int i, cpx *s)
{
    cpx m11 = pts[i].s11, e[6];
    *s = pts[i].s21;
    if (!terms_at(i, e)) return 0;
    cpx g = c_div(c_sub(m11, e[0]), c_sub(c_mul(m11, e[1]), e[2]));
    cpx r = c_div(c_sub(*s, e[3]), e[5]);
    if (cal_enhanced) r = c_mul(r, c_sub(c_mk(1, 0), c_mul(e[1], g)));
    *s = r;
    return 1;
}
static float s21_db(int i)                   /* -200..200: nothing at all (c_db's -999), inf and NaN kept off the sums */
{
    cpx s; s21_at(i, &s);
    float d = c_db(s);
    return d > 200 ? 200 : d >= -200 ? d : -200;
}
LOSS_SMALL static float s21_db_f(uint64_t f)            /* between two points; the caller keeps f inside the sweep */
{
    float pos = (float)(f - sweep_cfg.start) / (float)step_hz();
    int k = (int)pos;
    if (k > sweep_cfg.points - 2) k = sweep_cfg.points - 2;
    float a = s21_db(k), b = s21_db(k + 1);
    return a + (b - a) * (pos - (float)k);
}

/* How much loss the unit can still tell from nothing, in dB, in 5 dB steps, 10-60.
 * The isolation term e30 is what PORT 2 hears with nothing joined (the LOAD step reads it; NOTES.md: "isolation
 * is the receiver's noise floor", no coherent leak). Its mean power over the range against the thru term e10e32
 * is the floor under the thru. The live screens sweep with 1 capture a point (vna_fast), the calibration with
 * 2-4 (avg_for): up to 6 dB more noise, and 14 dB more keeps a reading within about 1 dB. So: floor + 20 dB.
 * Never more than 60 dB, the figure DipStick settled on for the H4 (8c86306): with 10/20/30 dB SMA attenuators
 * and RG316 pigtails at 5.8 GHz nothing FPV needs more, and above it the floor estimate itself is noise. */
#define LOSS_MAX 60
LOSS_SMALL static int loss_limit(void)
{
    uint64_t cs, ce; int cn; float sum = 0; int n = 0;
    if (cal_range(&cs, &ce, &cn) || cn < 2) return LOSS_MAX;
    for (int k = 0; k < cn; k++) {
        uint64_t f = cs + (ce - cs) * (uint64_t)k / (uint64_t)(cn - 1);
        cpx e[6];
        if (f < sweep_cfg.start || f > sweep_cfg.stop || cal_terms_get(k, e)) continue;
        float d = c_abs2(e[5]);
        if (d > 0) { sum += c_abs2(e[3]) / d; n++; }
    }
    if (!n || sum <= 0) return LOSS_MAX;
    int lim = (int)(-0.5f * c_db(c_mk(sum / (float)n, 0))) - 20;     /* c_db: 20 log10 of a magnitude; log10f would cost 700 bytes */
    lim -= lim % 5;
    return lim > LOSS_MAX ? LOSS_MAX : lim < 10 ? 10 : lim;
}

/* The reference frequency of each channel table, MHz, where its row on this screen reads (chans[] order).
 * Not the middle of all its channels: the 5.8 GHz table runs from X (4990) to E (5945), and 5800 is where
 * A, B, F and R sit. 1.2 GHz: the middle of its 8 channels; 3.3 GHz: the middle of 2870-4070; 2.4 GHz: 2440, the middle of
 * the 2.4 GHz ISM band where most 2.4 video and links sit. 0: no row. */
static const uint16_t loss_ref[NCHAN] = { 5800, 1220, 3470, 2440, 868, 915 };

/* "-20.1 dB" / "+12.0 dB" / "over 60 dB" */
LOSS_SMALL static char *db_str(char *p, float db, int lim)
{
    if (db < -(float)lim) { p = add(p, TR("понад ", "over ")); p = dt_fmt_uint(p, (uint32_t)lim); return add(p, TR(" дБ", " dB")); }
    if (db >= 0.05f) *p++ = '+';
    if (db > -0.05f && db < 0.05f) db = 0;            /* no "-0.0" */
    p = dt_fmt_fixed(p, db, 1);
    return add(p, TR(" дБ", " dB"));
}
static float floor_to(float v, float st) { float q = v / st; int k = (int)q; if ((float)k > q) k--; return (float)k * st; }

/* dB over the sweep: the mean of the points under each column, the scale following the data
 * (steps of 0.5, 1, 2, 5, 10 or 20 dB), 0 dB (green) and the limit (red) dashed when they are in view. */
LOSS_SMALL static void loss_graph(int y0, int h, float mn, float mx, int lim)
{
    enum { N = 71, GX = 30, GW = 279 };
    static const float steps[6] = { 0.5f, 1, 2, 5, 10, 20 };
    int16_t pt[2 * N];
    float lo = mn < -(float)lim ? -(float)lim : mn, hi = mx < lo ? lo : mx, st = 20;
    for (int i = 0; i < 6; i++) if ((hi - lo) / steps[i] <= 4.0f) { st = steps[i]; break; }
    float bot = floor_to(lo, st), top = -floor_to(-hi, st);
    if (top - bot < 2 * st) { top += st; if (top - bot < 2 * st) bot -= st; }
#define LY(v) (y0 + (int)((top - (v)) * (float)h / (top - bot)))
    char t[16];
    for (float v = bot; v <= top + st / 2; v += st) {
        int y = LY(v);
        dt_fmt_fixed(t, v, st < 1 ? 1 : 0);
        txt(GX - 3, y - 7, &dt_font_small, C->muted, DT_RIGHT, t);
        if (v > bot + st / 2 && v < top - st / 2) dt_hdash(GX, y, GW, 1, 2, 4, C->border);
    }
    if (0 > bot && 0 < top) dt_hdash(GX, LY(0), GW, 1, 6, 3, C->good);
    if (-(float)lim > bot && -(float)lim < top) dt_hdash(GX, LY(-(float)lim), GW, 1, 6, 3, C->warn);
    freq_axis(GX, GW, y0, h);
    dt_frame(GX, y0, GW, h, 1, C->border);
    int n = sweep_cfg.points;
    for (int k = 0; k < N; k++) {
        int a = k * n / N, b = (k + 1) * n / N, m = 0; float s = 0;
        for (int i = a; i < b && i < n; i++) { float d = s21_db(i); s += d < bot ? bot : d; m++; }
        float v = m ? s / (float)m : bot;
        v = v > top ? top : v < bot ? bot : v;
        pt[2 * k] = (int16_t)(GX + k * (GW - 1) / (N - 1));
        pt[2 * k + 1] = (int16_t)LY(v);
    }
    dt_polyline(pt, N, 2, C->trace_color);
    dt_text(GX + GW - 4, y0 + 3, &dt_font_small, C->muted, DT_RIGHT, TR("дБ", "dB"));
#undef LY
}

/* A power share in percent: whole, "0.4%" under 1, "<0.1%" under 0.1 (`left`: 100 minus it, ">99.9%"). */
LOSS_SMALL static char *pct_str(char *p, float thru, int left)
{
    if (thru < 0.1f) p = add(p, left ? ">99.9" : "<0.1");
    else if (thru < 0.95f) p = dt_fmt_fixed(p, left ? 100.0f - thru : thru, 1);
    else { uint32_t t = (uint32_t)(thru + 0.5f); p = dt_fmt_uint(p, left ? 100 - t : t); }   /* the two always add up to 100 */
    return add(p, "%");
}
/* dB in words for who does not think in dB: "15% lost" / "85% gets through"; with less in the way than at
 * THRU, "17% more" / "than at THRU"; an amplifier (3 dB up) "x100 power". */
LOSS_SMALL static void draw_share(float db)
{
    char b[24], *p; const char *w;
    if (db > -0.05f && db < 0.05f) db = 0;              /* as the dB beside it: 0.0 */
    float r = db_ratio(db);
    if (db <= 0) { pct_str(b, r * 100.0f, 1); w = TR("втрачено", "lost"); }
    else if (db < 3.0f) { p = dt_fmt_uint(b, (uint32_t)((r - 1.0f) * 100.0f + 0.5f)); add(p, "%"); w = TR("більше", "more"); }
    else { p = add(b, "x"); dt_fmt_fixed(p, r, r < 9.95f ? 1 : 0); w = TR("потужність", "power"); }
    dt_text(DT_W - 14, HERO_R1 + 5, &dt_font_body, C->text, DT_RIGHT, w);
    txt(DT_W - 14 - dt_text_width(&dt_font_body, w) - 6, HERO_R1, &dt_font_big, C->strong, DT_RIGHT, b);
    if (db <= 0) { p = pct_str(b, r * 100.0f, 0); add(p, TR(" доходить", " gets through")); }
    else add(b, TR("ніж при THRU", "than at THRU"));
    txt(DT_W - 14, HERO_R2 + 4, &dt_font_body, C->muted, DT_RIGHT, b);
}

LOSS_SMALL static void draw_loss(void)
{
    char b[64], *p;
    if (!cal_thru()) {                       /* port 1 is calibrated (draw_extra checked), the THRU step is missing */
        dt_text(DT_W / 2, 170, &dt_font_big, C->warn, DT_CENTER, TR("Потрібен крок THRU", "Needs the THRU step"));
        dt_text(DT_W / 2, 204, &dt_font_body, C->para, DT_CENTER, TR("Натисніть THRU і з'єднайте PORT 1 з PORT 2", "Press THRU and join PORT 1 to PORT 2 with"));
        dt_text(DT_W / 2, 222, &dt_font_body, C->para, DT_CENTER, TR("кабелями, якими будете міряти.", "the cables you will measure with."));
        dt_text(DT_W / 2, 240, &dt_font_body, C->para, DT_CENTER, TR("Один вимір, без нічого між ними.", "One reading, nothing between them."));
        return;
    }
    int lim = loss_limit(), n = sweep_cfg.points, under = 0;
    float mn = INFINITY, mx = -INFINITY, sum = 0;
    for (int i = 0; i < n; i++) {
        float d = s21_db(i);
        if (d < mn) mn = d;
        if (d > mx) mx = d;
        if (d < -(float)lim) { under++; d = -(float)lim; }   /* past the floor: counted at the floor */
        sum += d;
    }
    float avg = sum / (float)n;
    int deep = 2 * under > n;                /* most of the range is past what the unit can tell */
    int gain = !deep && avg >= 0.05f;
    dt_color_t col = deep ? C->warn : gain ? C->good : C->accent_text;

    /* the answer: the mean over the range */
    hero_panel(col);
    dt_text(14, HERO_LBL, &dt_font_small, C->muted, DT_LEFT, deep ? TR("ВТРАТИ, ЩОНАЙМЕНШЕ", "LOSS, AT LEAST")
            : gain ? TR("ПІДСИЛЕННЯ, СЕРЕДНЄ ПО ДІАПАЗОНУ", "GAIN, MEAN OVER THE RANGE") : TR("ВТРАТИ, СЕРЕДНЄ ПО ДІАПАЗОНУ", "LOSS, MEAN OVER THE RANGE"));
    if (deep) { b[0] = '-'; dt_fmt_uint(b + 1, (uint32_t)lim); }      /* "at least" in words: the huge font has no ">" */
    else dt_fmt_fixed(b, avg > -0.05f && avg < 0.05f ? 0.0f : avg, 1);   /* no '+' (the huge font has none: GAIN and the colour say it), no "-0.0" */
    hero_num(b, deep ? C->warn : C->strong, TR("дБ", "dB"));
    int y = HERO_B + 6;
    if (deep) { dt_text(14, y, &dt_font_body, C->para, DT_LEFT, TR("Далі прилад не відрізнить від нічого.", "Past that the unit cannot tell it from nothing.")); y += 22; }
    else draw_share(avg);

    /* the reading at the reference frequency of each channel table in the range */
    unsigned fit = chan_fit();
    for (int i = 0; i < NCHAN; i++) {
        if (!(fit >> i & 1) || !loss_ref[i]) continue;
        uint64_t f = (uint64_t)loss_ref[i] * MHZ;
        if (f < sweep_cfg.start || f > sweep_cfg.stop) continue;
        float d = s21_db_f(f);
        p = dt_fmt_uint(b, loss_ref[i]); add(p, TR(" МГц", " MHz"));
        txt(14, y + 4, &dt_font_body, C->muted, DT_LEFT, b);
        if (d <= -0.05f && d >= -(float)lim) {
            p = pct_str(b, db_ratio(d) * 100.0f, 1); add(p, TR(" втрачено", " lost"));
            txt(DT_W - 118, y + 4, &dt_font_body, C->text, DT_RIGHT, b);
        }
        db_str(b, d, lim);
        txt(DT_W - 14, y, &dt_font_big, d < -(float)lim ? C->warn : C->text, DT_RIGHT, b);
        dt_hline(0, y + 26, DT_W, 1, C->rule);
        y += 28;
    }
    loss_graph(y + 10, DT_KEYS_Y - 22 - (y + 10), mn, mx, lim);
}
