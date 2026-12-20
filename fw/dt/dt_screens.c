/* Modified 2026-12 for BELFPV_VNA64 (github.com/AvToDj84/BELFPV_VNA64). */
/*
 * Dude Tested UI screens, see dt_screens.h
 * Portrait 320 x 480. GPL v3 or later, same as NanoVNA-D.
 */
#include <string.h>
#include <math.h>
#include "dt_screens.h"

//------------------------------------------------------------------------------
// Themes (one font, one accent; green/orange only for good/act)
//------------------------------------------------------------------------------
const dt_theme_t dt_themes[DT_THEME_COUNT] = {
  { "DT",                                     /* BELFPV: tactical green accent (was yellow), white on its fills */
    DT_RGB(0,0,0),       DT_RGB(26,26,26),   DT_RGB(232,232,232), DT_RGB(255,255,255), DT_RGB(140,140,140),
    DT_RGB(207,207,207), DT_RGB(90,90,90),   DT_RGB(38,38,38),    DT_RGB(44,118,52),   DT_RGB(126,200,80),
    DT_RGB(255,255,255), DT_RGB(46,224,127), DT_RGB(255,158,27),  DT_RGB(126,200,80),  DT_RGB(10,26,12),
    DT_RGB(47,122,85),   DT_RGB(255,208,0) },
  { "NIGHT",
    DT_RGB(0,0,0),       DT_RGB(22,4,4),     DT_RGB(200,70,58),   DT_RGB(255,90,74),   DT_RGB(122,42,34),
    DT_RGB(166,58,48),   DT_RGB(74,20,16),   DT_RGB(34,8,6),      DT_RGB(200,40,28),   DT_RGB(255,106,85),
    DT_RGB(0,0,0),       DT_RGB(255,138,112),DT_RGB(255,106,85),  DT_RGB(255,90,74),   DT_RGB(20,3,2),
    DT_RGB(90,26,20),   DT_RGB(255,106,85) },
  { "DAY",
    DT_RGB(255,255,255), DT_RGB(241,238,228),DT_RGB(26,26,26),    DT_RGB(0,0,0),       DT_RGB(94,94,94),
    DT_RGB(42,42,42),    DT_RGB(138,138,138),DT_RGB(214,210,198), DT_RGB(20,70,184),   DT_RGB(20,70,184),
    DT_RGB(255,255,255), DT_RGB(11,122,59),  DT_RGB(184,80,0),    DT_RGB(20,70,184),   DT_RGB(227,234,248),
    DT_RGB(74,154,108),   DT_RGB(20,70,184) },
  { "PHOSPHOR",
    DT_RGB(2,10,4),      DT_RGB(10,31,15),   DT_RGB(108,240,140), DT_RGB(184,255,200), DT_RGB(47,122,69),
    DT_RGB(88,200,116),  DT_RGB(31,90,48),   DT_RGB(14,42,22),    DT_RGB(51,255,102),  DT_RGB(51,255,102),
    DT_RGB(2,16,6),      DT_RGB(184,255,200),DT_RGB(51,255,102),  DT_RGB(51,255,102),  DT_RGB(6,24,11),
    DT_RGB(31,90,48),   DT_RGB(51,255,102) },
  { "CB SAFE",
    DT_RGB(0,0,0),       DT_RGB(20,26,36),   DT_RGB(232,232,232), DT_RGB(255,255,255), DT_RGB(140,148,158),
    DT_RGB(207,211,216), DT_RGB(86,96,108),  DT_RGB(35,42,51),    DT_RGB(255,158,27),  DT_RGB(255,179,71),
    DT_RGB(0,0,0),       DT_RGB(77,163,255), DT_RGB(255,158,27),  DT_RGB(255,158,27),  DT_RGB(26,20,10),
    DT_RGB(44,92,140),   DT_RGB(255,179,71) },
};

//------------------------------------------------------------------------------
// Number formatting (no printf)
//------------------------------------------------------------------------------
char *dt_fmt_uint(char *p, uint32_t v) {
  char tmp[12];
  int n = 0;
  do { tmp[n++] = '0' + v % 10; v /= 10; } while (v);
  while (n) *p++ = tmp[--n];
  *p = 0;
  return p;
}

char *dt_fmt_fixed(char *p, float v, int decimals) {
  if (v < 0) { *p++ = '-'; v = -v; }
  // Cap the size: an infinite or huge value (a loss of an open, R and X near an open) would make the
  // cast below undefined and the text longer than the buffers it goes into. Nothing shown needs more.
  if (!(v < 99999.0f)) v = 99999.0f;               // (99999.99 would round up to 100000 in float; NaN too)
  uint32_t scale = 1;
  for (int i = 0; i < decimals; i++) scale *= 10;
  uint32_t n = (uint32_t)(v * scale + 0.5f);
  p = dt_fmt_uint(p, n / scale);
  if (decimals) {
    *p++ = '.';
    uint32_t f = n % scale;
    for (uint32_t d = scale / 10; d; d /= 10) { *p++ = '0' + (f / d) % 10; }
    *p = 0;
  }
  return p;
}

uint8_t dt_en = 1;                         // English unless Settings switched to Ukrainian
static char *cat(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }

//------------------------------------------------------------------------------
// Shared pieces
//------------------------------------------------------------------------------
static const dt_theme_t *T;

static void status_bar(const dt_model_t *m) {
  char buf[8];
  int x = 0, h = DT_STATUS_H;
  dt_rect(0, 0, 26, h - 1, T->accent);
  dt_text(13, 4, &dt_font_bodyb, T->on_accent, DT_CENTER, "BF");   // BELFPV_VNA64
  x = 26;
  int w = dt_text_width(&dt_font_small, m->title) + 14;
  dt_text(x + 7, 5, &dt_font_small, T->accent_text, DT_LEFT, m->title);
  if (m->help) {                                      // "?" in a box: tap the title for help
    int hx = x + w - 2;
    dt_frame(hx, 3, 15, 15, 1, T->muted);
    dt_text(hx + 8, 4, &dt_font_small, T->muted, DT_CENTER, "?");
    w += 17;
  }
  dt_vline(x + w, 0, h, 1, T->border);
  // right side cells, laid out from the right edge
  int r = DT_W;
  if (m->battery >= 0) {
    char *e = buf; if (m->usb) { memcpy(e, "USB ", 4); e += 4; }
    e = dt_fmt_uint(e, m->battery); e[0] = '%'; e[1] = 0;
    w = dt_text_width(&dt_font_small, buf) + 12;
    r -= w;
    dt_text(r + 6, 5, &dt_font_small, T->text, DT_LEFT, dt_strdup(buf));
    dt_vline(r, 0, h, 1, T->border);
  }
  if (m->z75) {
    w = dt_text_width(&dt_font_small, "75 " OHM) + 12;
    r -= w;
    dt_text(r + 6, 5, &dt_font_small, T->accent_text, DT_LEFT, "75 " OHM);
    dt_vline(r, 0, h, 1, T->border);
  }
  if (m->cal >= 0) {
    const char *s = m->cal == 5 ? TR("КАЛ ЗБІЙ", "CAL BAD") : m->cal == 4 ? TR("КАЛ СТАРА", "CAL OLD") : m->cal == 3 ? TR("КАЛ+PIG", "CAL+PIG") : m->cal == 2 ? "STARTER" : m->cal ? TR("КАЛ ОК", "CAL OK") : TR("БЕЗ КАЛ", "NO CAL");
    w = dt_text_width(&dt_font_small, s) + 12;
    r -= w;
    dt_text(r + 6, 5, &dt_font_small, m->cal == 1 ? T->text : m->cal == 3 ? T->accent_text : T->warn, DT_LEFT, s);
    dt_vline(r, 0, h, 1, T->border);
  }
  if (m->band) {
    w = dt_text_width(&dt_font_small, m->band) + 12;
    r -= w;
    dt_text(r + 6, 5, &dt_font_small, T->text, DT_LEFT, m->band);
    dt_vline(r, 0, h, 1, T->border);
  }
  dt_hline(0, h - 1, DT_W, 1, T->border);
}

static void tri_down(int cx, int cy, int s, dt_color_t c);
static void tri_up(int cx, int cy, int s, dt_color_t c);

static int key_count(const dt_model_t *m) {
  int n = 0;
  while (n < 5 && m->keys[n]) n++;
  return n;
}

static void key_geometry(const dt_model_t *m, int k, int *x, int *w) {
  int n = key_count(m);
  int units = n + (m->key_wide_last ? 1 : 0);
  int u = DT_W / (units ? units : 1);
  *x = k * u;
  *w = (k == n - 1) ? DT_W - k * u : u;
}

int dt_key_at(const dt_model_t *m, int x) {
  int n = key_count(m);
  for (int k = 0; k < n; k++) {
    int kx, kw;
    key_geometry(m, k, &kx, &kw);
    if (x >= kx && x < kx + kw) return k;
  }
  return -1;
}

static void soft_keys(const dt_model_t *m) {
  int n = key_count(m);
  if (!n) return;
  dt_hline(0, DT_KEYS_Y, DT_W, 1, T->accent);
  for (int k = 0; k < n; k++) {
    int x, w;
    key_geometry(m, k, &x, &w);
    bool main = (k == n - 1);
    // Every key is drawn as a button (filled, outlined, a gap between keys) so it
    // reads as one in every theme; the main action is filled with the accent color
    int bx = x + 2, bw = w - 4, by = DT_KEYS_Y + 4, bh = DT_KEYS_H - 7;
    if (main) dt_rect(bx, by, bw, bh, T->accent);
    else { dt_rect(bx, by, bw, bh, T->panel); dt_frame(bx, by, bw, bh, 1, T->border); }
    dt_color_t c = main ? T->on_accent : T->accent_text;
    if (m->keys[k][0] == DT_KEY_DOWN[0])    tri_down(x + w / 2, DT_KEYS_Y + DT_KEYS_H / 2, 14, c);
    else if (m->keys[k][0] == DT_KEY_UP[0]) tri_up(x + w / 2, DT_KEYS_Y + DT_KEYS_H / 2, 14, c);
    else dt_text(x + w / 2, DT_KEYS_Y + (DT_KEYS_H - dt_font_bodyb.height) / 2 + 1, &dt_font_bodyb, c, DT_CENTER, m->keys[k]);
  }
}

// Highlighted row background with the accent bar on the left
static void highlight(int y, int h, dt_color_t bar) {
  dt_rect(0, y, DT_W, h - 1, T->panel);
  dt_rect(0, y, 6, h - 1, bar);
}

// Word-wrapped text, returns the height used
static int wrap(int x, int y, int w, const dt_font_t *f, dt_color_t c, const char *s, int line_h) {
  char line[128];
  int lines = 0;
  while (*s) {
    int len = 0, fit = 0;
    while (s[len] && len < 127) {
      if (s[len] == ' ') {
        memcpy(line, s, len); line[len] = 0;
        if (dt_text_width(f, line) > w) break;
        fit = len;
      }
      len++;
    }
    if (!s[len]) {                                   // rest of the string
      memcpy(line, s, len); line[len] = 0;
      if (dt_text_width(f, line) <= w || !fit) fit = len;
    }
    if (!fit) fit = len;
    memcpy(line, s, fit); line[fit] = 0;
    dt_text(x, y + lines * line_h, f, c, DT_LEFT, dt_strdup(line));
    lines++;
    s += fit;
    while (*s == ' ') s++;
  }
  return lines * line_h;
}

// Number of lines wrap() would use
static int wrap_lines(int w, const dt_font_t *f, const char *s) {
  char line[128];
  int lines = 0;
  while (*s) {
    int len = 0, fit = 0;
    while (s[len] && len < 127) {
      if (s[len] == ' ') {
        memcpy(line, s, len); line[len] = 0;
        if (dt_text_width(f, line) > w) break;
        fit = len;
      }
      len++;
    }
    if (!s[len]) {
      memcpy(line, s, len); line[len] = 0;
      if (dt_text_width(f, line) <= w || !fit) fit = len;
    }
    if (!fit) fit = len;
    lines++;
    s += fit;
    while (*s == ' ') s++;
  }
  return lines;
}

static void tri_down(int cx, int cy, int s, dt_color_t c) {
  int16_t p[6] = {cx - s, cy - s / 2, cx + s, cy - s / 2, cx, cy + s - s / 4};
  dt_poly(p, 3, c);
}
static void tri_up(int cx, int cy, int s, dt_color_t c) {
  int16_t p[6] = {cx - s, cy + s / 2, cx + s, cy + s / 2, cx, cy - s + s / 4};
  dt_poly(p, 3, c);
}
static void tri_right(int cx, int cy, int s, dt_color_t c) {
  int16_t p[6] = {cx - s / 2, cy - s, cx - s / 2, cy + s, cx + s - s / 4, cy};
  dt_poly(p, 3, c);
}
static void check_mark(int x, int y, int s, int t, dt_color_t c) {
  int16_t p[6] = {x, y + s / 2, x + s / 3, y + s - s / 6, x + s, y};
  dt_polyline(p, 3, t, c);
}

//------------------------------------------------------------------------------
// Main menu and other lists
//------------------------------------------------------------------------------
static void build_list(const dt_model_t *m, int row_h) {
  int y = DT_STATUS_H;
  // Lists don't scroll: if this one would run under the keys, tighten the rows
  // (12 rows still leave 35 px each, room for the 25 px big text)
  int bot = m->keys[0] ? DT_KEYS_Y : DT_H;   // no keys (main menu, CALIBRATED): the rows run to the bottom
  if (m->n_items * row_h + m->head > bot - DT_STATUS_H) row_h = (bot - DT_STATUS_H - m->head) / m->n_items;
  char num[4];
  int base_h = row_h;
  for (int i = 0; i < m->n_items; i++, y += row_h) {
    const dt_item_t *it = &m->items[i];
    row_h = base_h + (i ? 0 : m->head);
    if (!i && m->head) dt_rect(0, y, DT_W, row_h - 1, T->panel);   // the main action stands out
    bool sel = (i == m->sel);
    if (sel) highlight(y, row_h, T->accent);
    else dt_hline(0, y + row_h - 1, DT_W, 1, T->rule);
    int x = 18;
    if (m->numbered) {
      char *e = dt_fmt_uint(num, i); e[0] = '.'; e[1] = 0;      // "0." "1." ...: the flash slot of the row
      dt_text(x, y + (row_h - dt_font_small.height) / 2, &dt_font_small, sel ? T->accent_text : T->muted, DT_LEFT, dt_strdup(num));
      x += 22;
    }
    dt_text(x, y + (row_h - dt_font_big.height) / 2, &dt_font_big, sel ? T->accent_text : T->text, DT_LEFT, it->label);
    int r = DT_W - 14;
    if (sel) { tri_right(r - 4, y + row_h / 2, 6, T->accent_text); r -= 16; }
    if (it->value) {
      dt_color_t vc = it->value_good ? T->good : it->value_warn ? T->warn : (sel ? T->accent_text : T->muted);
      dt_text(r, y + (row_h - dt_font_small.height) / 2, &dt_font_small, vc, DT_RIGHT, it->value);
    }
  }
  row_h = base_h;
  // The note only if all of it fits above the keys (long lists leave no room)
  if (m->note && y + 18 + 18 * wrap_lines(DT_W - 36, &dt_font_body, m->note) <= bot - 4) {
    int ny = y + 10;
    dt_hline(14, ny, DT_W - 28, 1, T->rule);
    wrap(18, ny + 8, DT_W - 36, &dt_font_body, T->para, m->note, 18);
  }
}

//------------------------------------------------------------------------------
// Antenna check
//------------------------------------------------------------------------------
#define G_X 12
#define G_Y 336                              // room for the MODE sub-row above the graph
#define G_W 296
#define G_H 92

static const char *const cal_part[4] = {"OPEN", "SHORT", "LOAD", "THRU"};

#if defined(DT_HOST_PORT_ARROW)
#include "dt_port_arrow.h"   // the host's own picture of its ports: port_arrow() and DT_PORT1_HINT
#elif defined(DT_FV2)
static void port_arrow(void) {
  // NanoVNA-F V2: say which port, without pointing (the unit can be held more than one way)
  dt_text(DT_W / 2, 26, &dt_font_big, T->accent_text, DT_CENTER, "PORT 1");
  dt_text(DT_W / 2, 54, &dt_font_small, T->muted, DT_CENTER, "S11 " MDOT " PORT 2 is not used");
}
#define DT_PORT1_HINT "Screw the OPEN onto PORT 1. Finger-tight is enough."
#else
#define DT_PORT1_HINT TR("Накрутіть OPEN на PORT 1 (туди показує стрілка). Затягніть рукою.", "Screw the OPEN onto PORT 1, the connector the arrow points at. Finger-tight is enough.")
static void port_arrow(void) {
  // H4 held with the ports on top: PORT 1 (S11) top right, PORT 2 top left
  static const int16_t arrow[] = {281, 2, 305, 32, 291, 32, 291, 84, 271, 84, 271, 32, 257, 32};
  dt_poly(arrow, 7, T->accent);
  dt_text(250, 34, &dt_font_big, T->accent_text, DT_RIGHT, "PORT 1");
  dt_text(250, 60, &dt_font_small, T->muted, DT_RIGHT, TR("S11 " MDOT " справа", "S11 " MDOT " top right"));
  dt_rect(53, 0, 16, 9, T->border);
  dt_rect(57, 9, 8, 5, T->border);
  dt_text(61, 20, &dt_font_small, T->muted, DT_CENTER, "PORT 2");
  dt_text(61, 34, &dt_font_small, T->muted, DT_CENTER, TR("вільний", "not used"));
}
#endif

static void cal_header(const dt_model_t *m, int y, const char *right) {
  char b[64], *p;
  dt_hline(0, y, DT_W, 1, T->border);
  p = cat(b, TR("КАЛІБРУВАННЯ ", "CALIBRATE "));
  p = cat(p, MDOT " ");
  p = cat(p, m->cal_name ? m->cal_name : "");
  dt_text(14, y + 6, &dt_font_small, T->accent_text, DT_LEFT, dt_strdup(b));
  dt_text(DT_W - 14, y + 6, &dt_font_small, T->muted, DT_RIGHT, right);
  dt_hline(0, y + 23, DT_W, 1, T->border);
}

static void build_cal_step(const dt_model_t *m) {
  char b[160], step[24];   // longest line: "Step 2 needs the SHORT. Check the part on PORT 1 and measure again." (68 with the NUL)
  char *p;
  if (m->cal_thru) {
    // The THRU step (from DipStick 3c180cd, 55cb9a4): the cable as a picture, an arrow at each port
    // (PORT 2 top left, PORT 1 top right, as port_arrow() draws them), joined below
    static const int16_t arrow1[] = {281, 2, 305, 32, 291, 32, 291, 84, 271, 84, 271, 32, 257, 32};
    static const int16_t arrow2[] = {61, 2, 85, 32, 71, 32, 71, 84, 51, 84, 51, 32, 37, 32};
    dt_poly(arrow1, 7, T->accent);
    dt_poly(arrow2, 7, T->accent);
    dt_rect(71, 70, 200, 14, T->accent);
    dt_text(92, 22, &dt_font_big, T->accent_text, DT_LEFT, "PORT 2");
    dt_text(250, 22, &dt_font_big, T->accent_text, DT_RIGHT, "PORT 1");
    dt_text(DT_W / 2, 50, &dt_font_small, T->muted, DT_CENTER, TR("з'єднані кабелем", "joined by a cable"));
    cal_header(m, 92, TR("НЕОБОВ'ЯЗКОВО", "OPTIONAL"));
    dt_text(18, 126, &dt_font_title, T->strong, DT_LEFT, TR("Поставте THRU", "Connect the THRU"));   // the title font has these letters only
    wrap(18, 168, DT_W - 36, &dt_font_body, T->para,
         TR("З'єднайте PORT 1 і PORT 2 своїми кабелями, без нічого між ними. Потім ВИМІРЯТИ.",
            "Join PORT 1 to PORT 2 with the cables you will measure with, nothing between. Then MEASURE."), 18);
  } else {
  port_arrow();
  p = cat(step, TR("КРОК ", "STEP ")); p = dt_fmt_uint(p, m->cal_step + 1); cat(p, TR(" / 3", " OF 3"));
  cal_header(m, 92, dt_strdup(step));
  p = cat(b, TR("Поставте ", "Attach the ")); cat(p, cal_part[m->cal_step]);
  dt_text(18, 126, &dt_font_title, T->strong, DT_LEFT, dt_strdup(b));
  if (m->cal_step == 0)
    wrap(18, 168, DT_W - 36, &dt_font_body, T->para,
         DT_PORT1_HINT, 18);
  else {
    p = cat(b, TR("Замініть на ", "Swap in the ")); p = cat(p, cal_part[m->cal_step]); cat(p, TR(" на PORT 1 і натисніть ВИМІРЯТИ.", " on PORT 1, then press MEASURE."));
    wrap(18, 168, DT_W - 36, &dt_font_body, T->para, dt_strdup(b), 18);
  }
  }
  int y = 224, rh = 30;                  // not tapped: 30 px leaves the keys their 80
  for (int i = 0; i < (m->cal_thru ? 4 : 3); i++, y += rh) {
    char n[2] = {(char)('1' + i), 0};
    bool cur = (i == m->cal_step), done = (m->cal_done_mask >> i) & 1;
    if (cur) highlight(y, rh, m->cal_warn ? T->warn : T->accent);
    else dt_hline(0, y + rh - 1, DT_W, 1, T->rule);
    dt_text(18, y + (rh - dt_font_body.height) / 2, &dt_font_body, T->muted, DT_LEFT, dt_strdup(n));
    dt_text(40, y + (rh - dt_font_big.height) / 2, &dt_font_big, cur ? T->accent_text : done ? T->muted : T->text, DT_LEFT, cal_part[i]);
    if (cur && m->cal_busy)
      dt_text(DT_W - 14, y + (rh - dt_font_small.height) / 2, &dt_font_small, T->accent_text, DT_RIGHT, TR("вимірюю...", "measuring..."));
    else if (cur && m->cal_warn)
      dt_text(DT_W - 14, y + (rh - dt_font_small.height) / 2, &dt_font_small, T->warn, DT_RIGHT,
              m->cal_thru ? TR("немає сигналу", "no signal") : TR("перевірте", "check part"));
    else if (cur) {
      dt_text(DT_W - 14, y + (rh - dt_font_small.height) / 2, &dt_font_small, T->accent_text, DT_RIGHT, TR("зараз", "now"));
      tri_right(DT_W - 14 - dt_text_width(&dt_font_small, TR("зараз", "now")) - 15, y + rh / 2, 5, T->accent_text);   // clear of the word in either language
    } else if (done) {
      dt_text(DT_W - 14, y + (rh - dt_font_small.height) / 2, &dt_font_small, T->good, DT_RIGHT, TR("готово", "done"));
      check_mark(DT_W - 14 - dt_text_width(&dt_font_small, TR("готово", "done")) - 22, y + rh / 2 - 5, 10, 2, T->good);
    } else if (i == 2)
      dt_text(DT_W - 14, y + (rh - dt_font_small.height) / 2, &dt_font_small, T->muted, DT_RIGHT, "50 " OHM);
  }
  y += m->cal_thru ? 6 : 10;
  if (m->cal_thru) {                                  // four rows leave room for two lines, not for the box (DipStick 3c180cd)
    if (m->cal_warn) {
      int16_t t[6] = {28, (int16_t)y, 40, (int16_t)(y + 22), 16, (int16_t)(y + 22)};
      dt_poly(t, 3, T->warn);
      dt_rect(27, y + 8, 2, 7, T->bg);
      dt_rect(27, y + 17, 2, 2, T->bg);
      dt_text(50, y - 2, &dt_font_bodyb, T->warn, DT_LEFT, TR("PORT 2 НІЧОГО НЕ ЧУЄ", "PORT 2 HEARS NOTHING"));
      p = cat(b, TR("Кабель на 2 порти або ", "Put the cable on both ports, or ")); p = cat(p, m->keys[0] ? m->keys[0] : ""); cat(p, ".");   // SKIP, or BACK
      wrap(50, y + 16, DT_W - 64, &dt_font_body, T->para, dt_strdup(b), 17);
    } else {
      dt_frame(18, y + 2, 20, 20, 2, T->muted);
      dt_rect(27, y + 6, 2, 2, T->muted);
      dt_rect(27, y + 10, 2, 8, T->muted);
      wrap(50, y, DT_W - 68, &dt_font_body, T->muted,
           TR("Лише для екрана Втрати / підсилення. Інші екрани працюють і без нього.",
              "For the Loss / Gain screen only. The other screens work without it."), 18);
    }
    soft_keys(m);
    return;
  }
  if (m->cal_warn) {
    int bh = 76;
    dt_frame(14, y, DT_W - 28, bh, 2, T->warn);
    int16_t t[6] = {36, (int16_t)(y + 14), 48, (int16_t)(y + 36), 24, (int16_t)(y + 36)};
    dt_poly(t, 3, T->warn);
    dt_rect(35, y + 21, 2, 8, T->bg);
    dt_rect(35, y + 31, 2, 2, T->bg);
    const char *msg = NULL;
    if (m->cal_warn == 4) {
      dt_text(60, y + 12, &dt_font_big, T->warn, DT_LEFT, TR("OPEN схожий на LOAD", "OPEN read like a LOAD"));
      msg = TR("Поставте OPEN на PORT 1.", "Put the OPEN back on PORT 1.");
    } else if (m->cal_warn == 5) {                  // the OPEN and SHORT steps measured the same part
      dt_text(60, y + 12, &dt_font_big, T->warn, DT_LEFT, TR("OPEN і SHORT однакові", "OPEN and SHORT match"));
      msg = TR("Одна з деталей не та. Поставте OPEN і натисніть ПОВТОР OPEN.",           // two lines: three run over the frame
               "One of them was the wrong part. Put the OPEN on PORT 1 and press REDO OPEN.");
    } else if (m->cal_warn == 6) {                  // OPEN and SHORT alike on part of the range: m->note says where
      dt_text(60, y + 12, &dt_font_big, T->warn, DT_LEFT, m->note);
      msg = TR("Там OPEN і SHORT однакові. Затягніть SHORT, перевірте штир.",
               "OPEN and SHORT read alike there. Tighten the SHORT, check its pin.");
    } else {
      p = cat(b, TR("Схоже на ", "Looks like "));
      p = cat(p, m->cal_warn == 1 ? "OPEN" : m->cal_warn == 2 ? "SHORT" : "LOAD");
      dt_text(60, y + 12, &dt_font_big, T->warn, DT_LEFT, dt_strdup(b));
      p = cat(b, TR("Потрібен ", "This step needs "));
      p = cat(p, cal_part[m->cal_step]); cat(p, TR(". Перевірте PORT 1.", ". Check PORT 1."));
    }
    wrap(60, y + 40, DT_W - 88, &dt_font_body, T->para, msg ? msg : dt_strdup(b), 17);
  } else {
    dt_frame(18, y + 2, 20, 20, 2, T->muted);
    dt_rect(27, y + 6, 2, 2, T->muted);
    dt_rect(27, y + 10, 2, 8, T->muted);
    wrap(50, y, DT_W - 68, &dt_font_body, T->muted,
         TR("Прилад попередить про явно не ту деталь.", "You get a warning for a clearly wrong part."), 18);
  }
  soft_keys(m);
}

//------------------------------------------------------------------------------
void dt_screen_build(const dt_model_t *m) {
  T = &dt_themes[m->theme < DT_THEME_COUNT ? m->theme : 0];
  dt_gfx_begin(T->bg);
  switch (m->screen) {                     /* only the screens used here: the rest is dropped at link */
    case DT_SCR_MENU:     status_bar(m); build_list(m, DT_MENU_ROW_H); soft_keys(m); break;
    case DT_SCR_LIST:     status_bar(m); build_list(m, DT_LIST_ROW_H); soft_keys(m); break;
    case DT_SCR_CAL_STEP: build_cal_step(m); break;
    default: break;
  }
}
