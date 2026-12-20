/* Modified 2026-12 for BELFPV_VNA64 (github.com/AvToDj84/BELFPV_VNA64). */
/*
 * Dude Tested UI screens. Builds each screen's display list from a plain data
 * model (dt_model_t), so the same code draws on the NanoVNA-H4 and on a PC.
 * GPL v3 or later, same as NanoVNA-D.
 */
#pragma once
#include "dt_gfx.h"

typedef struct {
  const char *name;
  dt_color_t bg, panel, text, strong, muted, para, border, rule, accent, accent_text,
             on_accent, good, warn, trace_color, band_fill, two_line,
             mid;          // between good and warn: SWR 1.5-2, cable 1-3 dB (yellow: it is a scale, not the accent)
} dt_theme_t;

#define DT_THEME_COUNT 5
extern const dt_theme_t dt_themes[DT_THEME_COUNT];

enum {
  DT_SCR_MENU = 0,     // main menu
  DT_SCR_LIST,         // generic list (ranges, settings, calibration done)
  DT_SCR_CAL_STEP,     // calibration: attach OPEN / SHORT / LOAD
};

#define DT_LIST_MAX   12
// Glyphs outside ASCII in the DipStick fonts
#define OHM    "\x7f"
#define MDOT   "\x80"
#define MINUS  "\x81"


typedef struct {
  const char *label;
  const char *value;     // right-hand text, may be NULL
  uint8_t value_good;    // draw value in the "good" color
  uint8_t value_warn;    // draw value in the "warn" color
} dt_item_t;

typedef struct {
  uint8_t screen, theme;
  // status bar
  const char *title;           // e.g. "ANTENNA"
  const char *band;            // the range, or NULL
  int8_t cal;                  // 1 ok, 0 none, -1 not shown, 2 starter, 3 +PIG, 4 old (temperature), 5 bad (|G| > 1.15)
  uint8_t help;                // a help page exists: tap the title for it
  uint8_t z75;                 // 75 ohm reference in use
  int8_t battery;              // percent, -1 unknown
  uint8_t usb;                 // a computer is connected
  // keys along the bottom (up to 5, last one is the main action); NULL = unused.
  // DT_KEY_DOWN / DT_KEY_UP draw as a triangle instead of text.
  const char *keys[5];
  uint8_t key_wide_last;       // 1: last key takes double width (3 keys)
  // list screens (menu, ranges, settings)
  dt_item_t items[DT_LIST_MAX];
  uint8_t n_items, sel, numbered;   // numbered: "0." "1." ... in front of each row
  uint8_t head;          // the first row is this much taller
  const char *note;            // description under the list
  // calibration
  uint8_t cal_step;            // 0 open, 1 short, 2 load, 3 thru (with cal_thru)
  uint8_t cal_thru;            // the THRU step: PORT 1 joined to PORT 2, optional; cal_warn 1 = PORT 2 hears nothing
  uint8_t cal_done_mask;       // bit per finished step
  uint8_t cal_warn;            // 0 none, else what the part reads like: 1 open, 2 short, 3 load; 4 the OPEN step was a load; 5 OPEN and SHORT alike everywhere; 6 alike on part of the range (note: where)
  uint8_t cal_busy;            // measuring now
  const char *cal_name;        // the range being calibrated
} dt_model_t;

// Build the display list for the model's screen (call dt_gfx_render after)
void dt_screen_build(const dt_model_t *m);

// Interface language: English unless dt_en is cleared (Ukrainian)
extern uint8_t dt_en;
#define TR(uk, en) (dt_en ? (en) : (uk))      // (Ukrainian, English)

// Layout constants shared with touch handling
#define DT_STATUS_H   22
#define DT_KEYS_Y     400                 /* 80 px = 14 mm: a gloved finger, not a fingertip */
#define DT_KEYS_H     (DT_H - DT_KEYS_Y)
#define DT_MENU_ROW_H 62                 /* a finger target */
#define DT_HEAD_H     46                 /* extra height of the main menu's first row */
#define DT_KEY_DOWN   "\x01"
#define DT_KEY_UP     "\x02"
#define DT_LIST_ROW_H 38
// Which soft key a touch at x falls on (0..3), given the model's key layout
int dt_key_at(const dt_model_t *m, int x);

// Number formatting without printf (keeps float printf code out of flash)
char *dt_fmt_uint(char *p, uint32_t v);
char *dt_fmt_fixed(char *p, float v, int decimals);
