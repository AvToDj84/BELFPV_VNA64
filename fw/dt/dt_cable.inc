/* Modified 2026-12 for BELFPV_VNA64 (github.com/AvToDj84/BELFPV_VNA64). */
/* Cable loss: PORT 1, the far end of the cable open (or shorted). Included by dt_port.c.
 *
 * Ported from DipStick's Cable Check (HamRadioDude and contributors, GPL-3.0-or-later:
 * vna_modules/dt_analyzer.c dt_wrap / dt_loss_at / dt_cable_analyze, and its screen, build_cable in
 * dt_screens.c), adapted to MafiaVNA's corrected sweep and to the FPV video bands:
 *  - loss, one way = half the return loss, |G| averaged over 5 points (DipStick's dt_loss_at);
 *  - delay from a least-squares line through the unwrapped phase. x is counted in steps from the
 *    middle of the sweep, not in MHz from 0 Hz, so the single-precision sums do not cancel on a
 *    4.9-6.3 GHz sweep. The line's value at 0 Hz says open (0) or shorted (180 deg), as DipStick;
 *  - far end loaded: mean |G| under 0.3 (DipStick), or the phase far from a straight line: an
 *    antenna on the far end swings it through its resonance (MafiaVNA's addition: FPV cables are
 *    mostly checked with the antenna still on);
 *  - aliasing: a phase step of over 3/4 of a half turn between two points (DipStick), or a phase
 *    that rises with frequency (a cable never does: it turned more than a half turn a step).
 *    A cable over about twice the limit shown can turn a whole turn a step and read short: one
 *    sweep cannot see that, so the screen gives the longest cable the range can follow. */

#pragma GCC push_options
#pragma GCC optimize ("Os")                  /* flash is tight (the image must end by 0x08040000: 240 KB) and this is not hot */

/* velocity factors of the usual FPV coax: the VF key steps through them; not saved */
static const struct { uint8_t vf; const char *uk, *en; } cab_coax[] = {
    { 70,  "RG316, RG178, напівжорсткий", "RG316, RG178, semi-rigid" },
    { 66,  "RG58, LMR-100",               "RG58, LMR-100" },
    { 85,  "LMR-200, LMR-240, LMR-400",   "LMR-200, LMR-240, LMR-400" },
    { 100, "електрична довжина",          "electrical length" },
};
#define NCOAX ((int)(sizeof cab_coax / sizeof cab_coax[0]))
static uint8_t cab_vf;
static void cable_vf_next(void) { cab_vf = (uint8_t)((cab_vf + 1) % NCOAX); dirty = 1; }
static uint16_t cab_vf_y;                    /* top of the length block on screen (tap it: next VF), 0 = not shown */

#define CAB_PI 3.14159265f
#define CAB_C  299792458.0f
enum { CAB_LOADED = 1, CAB_ALIAS = 2, CAB_SHORT = 4, CAB_ODD = 8 };   /* ODD: the phase is no straight line */
typedef struct { float delay, mag, step, zero; uint8_t flags; } cab_t;   /* delay: s, one way; step: Hz; zero: the phase line at 0 Hz */

static float cab_wrap(float a)
{
    int k = (int)(a / (2 * CAB_PI));                 /* the 0 Hz value can be hundreds of radians */
    a -= (float)k * 2 * CAB_PI;
    while (a >  CAB_PI) a -= 2 * CAB_PI;
    while (a < -CAB_PI) a += 2 * CAB_PI;
    return a;
}

/* |G| averaged over the 5 points around f (fewer at the edges): steadier */
static float cab_gamma_f(uint64_t f)
{
    int n = sweep_cfg.points, i = 0, k = 0;
    if (f > sweep_cfg.start) i = (int)((f - sweep_cfg.start + step_hz() / 2) / step_hz());
    if (i > n - 1) i = n - 1;
    float m = 0;
    for (int j = i - 2; j <= i + 2; j++) if (j >= 0 && j < n) { cpx g; gamma_at(j, &g); m += sqrtf(c_abs2(g)); k++; }
    m /= (float)k;
    return m > 1.0f ? 1.0f : m < 1e-4f ? 1e-4f : m;
}
static float cab_loss(float m) { return -10.0f * log10f(m); }   /* one way: half of -20 log10 |G| */

/* pass 0: the sums for the line; pass 1: how far the phase strays from it (RMS, rad) */
static float cab_pass(int pass, float *sy, float *sxy, float b, float a, float *mag, float *maxstep)
{
    int n = sweep_cfg.points;
    float mid = (float)(n - 1) * 0.5f, prev = 0, unw = 0, res = 0;
    for (int i = 0; i < n; i++) {
        cpx g; gamma_at(i, &g);
        float ph = atan2f(g.im, g.re);
        if (i) {
            float d = cab_wrap(ph - prev);
            if (!pass && fabsf(d) > *maxstep) *maxstep = fabsf(d);
            unw += d;
        } else unw = ph;
        prev = ph;
        float x = (float)i - mid;
        if (pass) { float e = unw - (a + b * x); res += e * e; continue; }
        *sy += unw; *sxy += x * unw; *mag += sqrtf(c_abs2(g));
    }
    return sqrtf(res / (float)n);
}

static void cab_analyze(cab_t *c)
{
    int n = sweep_cfg.points;
    float sy = 0, sxy = 0, mag = 0, maxstep = 0;
    c->flags = 0; c->step = (float)step_hz();
    cab_pass(0, &sy, &sxy, 0, 0, &mag, &maxstep);
    float sxx = (float)n * ((float)n * (float)n - 1.0f) / 12.0f;   /* sum of (i - mid)^2 */
    float b = sxy / sxx, a = sy / (float)n;                         /* rad a step; the phase mid-sweep */
    c->mag = mag / (float)n;
    c->delay = -b / (2 * CAB_PI * c->step) / 2;                     /* the round trip, halved */
    float fmid = (float)(sweep_cfg.start / 1000) * 1e3f + c->step * (float)(n - 1) * 0.5f;
    float e = cab_wrap(a - b * fmid / c->step);                     /* the line at 0 Hz */
    c->zero = e;
    if (e > CAB_PI / 2 || e < -CAB_PI / 2) c->flags |= CAB_SHORT;
    if (c->mag < 0.3f) c->flags |= CAB_LOADED;                      /* most of it soaked up at the far end */
    if (maxstep > 0.75f * CAB_PI || c->delay < -50e-12f) c->flags |= CAB_ALIAS;
    if (c->delay < 0) c->delay = 0;
    if (!(c->flags & CAB_LOADED) && cab_pass(1, 0, 0, b, a, 0, 0) > 0.35f) c->flags |= CAB_ODD;   /* before ALIAS on screen */
}

static char *cab_freq(char *p, uint64_t f)
{
    if (f >= 1000000000u) { p = dt_fmt_fixed(p, (float)(f / 1000) / 1e6f, 2); return add(p, TR(" ГГц", " GHz")); }
    p = dt_fmt_uint(p, (uint32_t)((f + MHZ / 2) / MHZ)); return add(p, TR(" МГц", " MHz"));
}
static char *cab_len(char *p, float m)
{
    if (m < 1.0f) { p = dt_fmt_uint(p, (uint32_t)(m * 100.0f + 0.5f)); return add(p, TR(" см", " cm")); }
    p = dt_fmt_fixed(p, m, m < 10.0f ? 2 : 1); return add(p, TR(" м", " m"));
}
static dt_color_t cab_color(float db) { return db < 1.0f ? C->good : db < 3.0f ? C->mid : C->warn; }

/* the nominal MHz of channel table i, from its name ("5.8 GHz" is 5800), else the middle of its sweep */
static uint32_t cab_band_mhz(int i)
{
    const char *s = chans[i].en;
    if (s[0] >= '0' && s[0] <= '9' && s[1] == '.' && s[2] >= '0' && s[2] <= '9') return (uint32_t)((s[0] - '0') * 1000 + (s[2] - '0') * 100);
    return (chans[i].span.lo + chans[i].span.hi) / 2u;
}

/* PIG: this cable becomes the pigtail the antenna screens take off (dt_port.c pig_strip). Only an open or
 * shorted end gives a model; over 3 dB one way the antenna's own reflection drowns in the cable's. */
static void pig_take(void)
{
    cab_t K;
    cab_analyze(&K);
    if (K.flags & CAB_LOADED) { pig_msg = 1; return; }      /* mean |G| under 0.3: a load, or over 2.6 dB one way */
    if (K.flags & (CAB_ODD | CAB_ALIAS)) { pig_msg = 2; return; }
    float sl = 0, sf = 0;
    for (int i = 2; i < sweep_cfg.points - 2; i++) {        /* least squares for loss = k sqrt(f) */
        float ghz = (float)(freq_at(i) / 1000) * 1e-6f;
        sl += cab_loss(cab_gamma_f(freq_at(i))) * sqrtf(ghz); sf += ghz;
    }
    float k = sf > 0 ? sl / sf : 0, gmid = (float)((sweep_cfg.start + sweep_cfg.stop) / 2000) * 1e-6f;
    if (k * sqrtf(gmid) > 3.0f) { pig_msg = 1; return; }
    pig.tau_ns = K.delay * 1e9f; pig.k = k;
    pig.phi0 = K.flags & CAB_SHORT ? cab_wrap(K.zero - CAB_PI) : K.zero;
    pig.lo = (uint16_t)(sweep_cfg.start / MHZ); pig.hi = (uint16_t)(sweep_cfg.stop / MHZ);
    pig.on = 1; pig_msg = 3;
}

static void cab_help(void)
{
    if (pig_msg) {                                   /* the PIG key's answer in place of the help */
        static const char *const uk[] = { "Кінець навантажений або втрати понад 3 дБ.", "Потрібен відкритий або замкнений кінець.", "Пігтейл увімкнено: антена без кабелю.", "Пігтейл вимкнено." };
        static const char *const en[] = { "Far end loaded, or over 3 dB loss.", "Needs an open or shorted far end.", "Pigtail on: Check and tables show the antenna.", "Pigtail off." };
        dt_text(14, DT_KEYS_Y - 31, &dt_font_body, pig_msg < 3 ? C->warn : C->accent_text, DT_LEFT, TR(uk[pig_msg - 1], en[pig_msg - 1]));
        return;
    }
    dt_text(14, DT_KEYS_Y - 40, &dt_font_body, C->para, DT_LEFT, TR("Дальній кінець відкритий (або замкнений).", "Far end open (or shorted)."));
    dt_text(14, DT_KEYS_Y - 22, &dt_font_body, C->para, DT_LEFT, TR("Втрати = в один бік.", "Loss = one way."));
}

static void draw_cable(void)
{
    cab_t K; char b[64], *p; int y;
    cab_analyze(&K);
    int vf = cab_coax[cab_vf].vf;
    cab_vf_y = 0;

    if (K.flags & (CAB_LOADED | CAB_ODD)) {          /* not an open or shorted cable: no reading */
        hero_panel(C->warn);
        dt_text(14, 28, &dt_font_big, C->warn, DT_LEFT, TR("Кінець навантажений", "Far end loaded"));
        dt_text(14, 54, &dt_font_body, C->text, DT_LEFT, TR("На кінці антена чи навантаження, або", "An antenna or load is on the far end, or"));
        dt_text(14, 71, &dt_font_body, C->text, DT_LEFT, TR("довгий кабель з втратами: показань немає.", "a long, lossy cable: no valid reading."));
        cab_help();
        return;
    }

    /* the band that matters: the channel table this range holds (the one chosen, if it is one of them)
     * at its nominal frequency; with no table in the range, or its band outside the sweep, the middle */
    unsigned fit = chan_fit(); int hb = -1;
    if (fit >> chan_i & 1) hb = chan_i;
    else for (int i = 0; i < NCHAN && hb < 0; i++) if (fit >> i & 1) hb = i;
    uint64_t fh = hb >= 0 ? (uint64_t)cab_band_mhz(hb) * MHZ : 0;
    if (fh < sweep_cfg.start || fh > sweep_cfg.stop) { hb = -1; fh = sweep_cfg.start + (sweep_cfg.stop - sweep_cfg.start) / 2; }
    float gh = cab_gamma_f(fh), lh = cab_loss(gh);

    /* the big answer: the loss there, the power that gets through, open or shorted */
    int sh = K.flags & CAB_SHORT;
    hero_panel(cab_color(lh));
    p = add(b, TR("ВТРАТИ В ОДИН БІК, ", "ONE-WAY LOSS AT "));
    if (hb >= 0) add(p, TR(chans[hb].uk, chans[hb].en)); else cab_freq(p, fh);
    txt(14, HERO_LBL, &dt_font_small, C->muted, DT_LEFT, b);
    dt_fmt_fixed(b, lh, lh < 9.995f ? 2 : 1); hero_num(b, C->strong, TR("дБ", "dB"));
    dt_text(DT_W - 14, HERO_R1, &dt_font_big, sh ? C->warn : C->good, DT_RIGHT, sh ? TR("ЗАМКНЕНИЙ", "SHORTED") : TR("ВІДКРИТИЙ", "OPEN END"));
    {                                        /* one way, the power ratio is |G| itself */
        const char *w = TR("доходить", "gets through"); int ww = dt_text_width(&dt_font_body, w);
        dt_text(DT_W - 14, HERO_R2 + 4, &dt_font_body, C->text, DT_RIGHT, w);
        p = dt_fmt_uint(b, (uint32_t)(gh * 100.0f + 0.5f)); add(p, "%");
        txt(DT_W - 14 - ww - 6, HERO_R2, &dt_font_big, cab_color(lh), DT_RIGHT, b);
    }

    /* the loss across the range: its edges, the other tables' bands, L1 and R1, low to high */
    uint64_t fr[2 + NCHAN], lo = freq_at(2), hi = freq_at(sweep_cfg.points - 3);   /* 5 whole points to average */
    int nr = 0;
    fr[nr++] = lo;
    for (int i = 0; i < NCHAN + 2; i++) {        /* then Lowband 1 and Raceband 1, by their frequency (ch58) */
        uint64_t f = (uint64_t)(i < NCHAN ? cab_band_mhz(i) : i == NCHAN ? ch58[5][0] : ch58[4][0]) * MHZ;
        if (i == hb || (i < NCHAN && !(fit >> i & 1)) || f <= lo || f >= hi || nr >= 4) continue;   /* at most 3: room for the length */
        int k = nr++;
        while (k > 1 && fr[k - 1] > f) { fr[k] = fr[k - 1]; k--; }
        fr[k] = f;
    }
    fr[nr++] = hi;
    dt_text(14, HERO_B + 5, &dt_font_small, C->muted, DT_LEFT, TR("ВТРАТИ ПО ДІАПАЗОНУ", "LOSS ACROSS THE RANGE"));
    y = ROW_Y;
    for (int i = 0; i < nr; i++, y += ROW_H) {
        float l = cab_loss(cab_gamma_f(fr[i]));
        dt_rect(0, y, 6, ROW_H - 2, cab_color(l));
        cab_freq(b, fr[i]); txt(14, y + 2, &dt_font_big, C->text, DT_LEFT, b);
        p = dt_fmt_fixed(b, l, 2); add(p, TR(" дБ", " dB")); txt(DT_W - 14, y + 2, &dt_font_big, cab_color(l), DT_RIGHT, b);
        dt_hline(0, y + ROW_H - 2, DT_W, 1, C->rule);
    }

    /* the length, from the delay and the velocity factor */
    float lenm = CAB_C * (float)vf / 100.0f * K.delay;
    float maxm = CAB_C * (float)vf / 100.0f * 0.375f / K.step / 2;   /* 3/4 of a half turn a step, round trip */
    y += 6;
    dt_text(14, y, &dt_font_small, C->muted, DT_LEFT, sh ? TR("ВІДСТАНЬ ДО ЗАМИКАННЯ", "DISTANCE TO THE SHORT") : TR("ДОВЖИНА КАБЕЛЮ", "CABLE LENGTH"));
    {                                        /* the VF as a button: the whole block is the target (dt_tap) */
        p = add(b, "VF "); dt_fmt_fixed(p, (float)vf / 100.0f, 2);
        int w = dt_text_width(&dt_font_bodyb, b) + 30, x = DT_W - 14 - w;
        dt_frame(x, y - 4, w, 22, 1, C->accent_text);
        txt(x + 8, y - 2, &dt_font_bodyb, C->accent_text, DT_LEFT, b);
        int16_t t[6] = { (int16_t)(x + w - 15), (int16_t)(y + 2), (int16_t)(x + w - 15), (int16_t)(y + 12), (int16_t)(x + w - 8), (int16_t)(y + 7) };
        dt_poly(t, 3, C->accent_text);
        cab_vf_y = (uint16_t)y;
    }
    if (K.flags & CAB_ALIAS) {
        dt_text(14, y + 18, &dt_font_big, C->warn, DT_LEFT, TR("Задовгий для діапазону", "Too long for this range"));
        dt_text(14, y + 46, &dt_font_body, C->para, DT_LEFT, TR("Для довжини оберіть вужчий діапазон.", "For the length, pick a narrower range."));
    } else {
        cab_len(b, lenm); txt(14, y + 18, &dt_font_big, C->strong, DT_LEFT, b);
        p = dt_fmt_fixed(b, K.delay * 1e9f, 2); add(p, TR(" нс в один бік", " ns one way"));
        txt(DT_W - 14, y + 22, &dt_font_body, C->muted, DT_RIGHT, b);
        dt_text(14, y + 46, &dt_font_small, C->muted, DT_LEFT, TR(cab_coax[cab_vf].uk, cab_coax[cab_vf].en));
        p = add(b, TR("межа ", "range limit ")); cab_len(p, maxm);
        txt(DT_W - 14, y + 46, &dt_font_small, C->muted, DT_RIGHT, b);
    }
    cab_help();
}
#pragma GCC pop_options
