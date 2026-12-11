/* Band plan, copied unchanged from DipStick dt_analyzer.c (GPL-3.0-or-later). */
const dt_band_t dt_bands[DT_BAND_COUNT] = {
  {  1800000,   2000000, "160m"},
  {  3500000,   4000000, "80m" },
  {  5330500,   5406500, "60m" },
  {  7000000,   7300000, "40m" },
  { 10100000,  10150000, "30m" },
  { 14000000,  14350000, "20m" },
  { 18068000,  18168000, "17m" },
  { 21000000,  21450000, "15m" },
  { 24890000,  24990000, "12m" },
  { 28000000,  29700000, "10m" },
  { 50000000,  54000000, "6m"  },
  {144000000, 148000000, "2m"  },
  {222000000, 225000000, "1.25m"},
  {420000000, 450000000, "70cm"},
  {902000000, 928000000, "33cm"},
  {1240000000U, 1300000000U, "23cm"},
  // LoRa / ISM (Meshtastic, sensors, gateways)
  {433050000, 434790000, "LoRa 433"},
  {863000000, 870000000, "LoRa 868"},
  {902000000, 928000000, "LoRa 915"},
  // Other services (antenna checks)
  {118000000, 137000000, "Airband"},
  {151820000, 154600000, "MURS"},
  {156000000, 162025000, "Marine"},
  {462550000, 467725000, "GMRS/FRS"},
  { 26965000,  27405000, "CB"},
};

// Sparse ITU edge overrides (flash). Bands not listed keep dt_bands[] edges.
static const struct { uint8_t band, region; freq_t lo, hi; } dt_edge_ov[] = {
  { 0, DT_ITU_R1,   1810000UL,   2000000UL },  // 160m from 1.81
  { 1, DT_ITU_R1,   3500000UL,   3800000UL },  // 80m to 3.8
  { 3, DT_ITU_R1,   7000000UL,   7200000UL },  // 40m to 7.2
  {10, DT_ITU_R1,  50000000UL,  52000000UL },  // 6m to 52
  {11, DT_ITU_R1, 144000000UL, 146000000UL },  // 2m to 146
  {13, DT_ITU_R1, 430000000UL, 440000000UL },  // 70cm 430-440
  { 1, DT_ITU_R3,   3500000UL,   3900000UL },  // 80m to 3.9
  { 3, DT_ITU_R3,   7000000UL,   7200000UL },  // 40m to 7.2
  {13, DT_ITU_R3, 420000000UL, 440000000UL },  // 70cm to 440
};

freq_t dt_target_freq = 0;   // 0 = use sweep center
int8_t dt_band = -1;         // -1 = no band preset
int8_t dt_mode = DT_MODE_BAND;
int8_t dt_itu = DT_ITU_R2;

//------------------------------------------------------------------------------
// Operating-mode targets by ITU region. Midpoint of the IARU segment for that
// mode, or a calling / centre-of-activity frequency for AM / FM / FT8.
// Index 0 = Region 1, 1 = Region 2, 2 = Region 3. 0 Hz = mode not used.
// Sources: IARU R1/R2/R3 HF plans, ARRL band plan (R2), Considerate Operator guide.
//------------------------------------------------------------------------------
static const freq_t dt_mode_hz[3][DT_BAND_COUNT][DT_MODE_COUNT - 1] = {
  { /* Region 1 (Europe / Africa) */
    /*            CW         DIGITAL         SSB            AM            FM */
    /* 160m  */ { 1824000UL,  1839000UL,  1921500UL,  1855000UL,         0 },
    /* 80m   */ { 3535000UL,  3585000UL,  3700000UL,         0,         0 },
    /* 60m   */ { 5360500UL,  5360500UL,  5359000UL,         0,         0 },
    /* 40m   */ { 7020000UL,  7074000UL,  7125000UL,         0,         0 },
    /* 30m   */ {10115000UL, 10140000UL,         0,         0,         0 },
    /* 20m   */ {14035000UL, 14084500UL, 14231000UL, 14286000UL,         0 },
    /* 17m   */ {18084000UL, 18105000UL, 18139000UL,         0,         0 },
    /* 15m   */ {21035000UL, 21090000UL, 21300500UL,         0,         0 },
    /* 12m   */ {24905000UL, 24925000UL, 24960000UL,         0,         0 },
    /* 10m   */ {28035000UL, 28110000UL, 28660000UL, 29100000UL, 29600000UL },
    /* 6m    */ {50050000UL, 50300000UL, 50200000UL,         0, 51510000UL },
    /* 2m    */ {144075000UL,144900000UL,144300000UL,       0,145500000UL },
    /* 1.25m */ {222075000UL,223580000UL,222100000UL,        0,223500000UL },
    /* 70cm  */ {432085000UL,        0, 432200000UL,         0,433500000UL },
    /* 33cm  */ {902100000UL,        0, 902100000UL,         0,927500000UL },
    /* 23cm  */ {1296100000UL,       0,1296100000UL,         0,1294500000UL },
    /* LoRa433*/{        0, 433920000UL,         0,         0,         0 },
    /* LoRa868*/{        0, 866500000UL,         0,         0,         0 },
    /* LoRa915*/{        0, 915000000UL,         0,         0,         0 },
    /* Air   */ {        0,         0,         0, 127500000UL,         0 },
    /* MURS  */ {        0,         0,         0,         0, 153210000UL },
    /* Marine*/ {        0,         0,         0,         0, 159012500UL },
    /* GMRS  */ {        0,         0,         0,         0, 465137500UL },
    /* CB    */ {        0,         0,  27385000UL,  27185000UL,         0 },
  },
  { /* Region 2 (Americas) — ARRL / FCC Extra */
    /* 160m  */ { 1821500UL,  1805000UL,  1921500UL,  1885000UL,         0 },
    /* 80m   */ { 3535000UL,  3585000UL,  3800000UL,  3885000UL,         0 },
    /* 60m   */ { 5360500UL,  5360500UL,  5359000UL,         0,         0 },
    /* 40m   */ { 7035000UL,  7097500UL,  7212500UL,  7290000UL,         0 },
    /* 30m   */ {10115000UL, 10140000UL,         0,         0,         0 },
    /* 20m   */ {14035000UL, 14082500UL, 14250000UL, 14286000UL,         0 },
    /* 17m   */ {18084000UL, 18105000UL, 18139000UL,         0,         0 },
    /* 15m   */ {21035000UL, 21090000UL, 21325000UL,         0,         0 },
    /* 12m   */ {24905000UL, 24925000UL, 24960000UL,         0,         0 },
    /* 10m   */ {28035000UL, 28110000UL, 28650000UL, 29100000UL, 29600000UL },
    /* 6m    */ {50050000UL, 50700000UL, 50200000UL,         0, 52525000UL },
    /* 2m    */ {144050000UL,145000000UL,144200000UL,        0,146520000UL },
    /* 1.25m */ {222075000UL,223580000UL,222100000UL,        0,223500000UL },
    /* 70cm  */ {432085000UL,        0, 432100000UL,         0,446000000UL },
    /* 33cm  */ {902100000UL,        0, 902100000UL,         0,927500000UL },
    /* 23cm  */ {1296100000UL,       0,1296100000UL,         0,1294500000UL },
    /* LoRa433*/{        0, 433920000UL,         0,         0,         0 },
    /* LoRa868*/{        0, 866500000UL,         0,         0,         0 },
    /* LoRa915*/{        0, 915000000UL,         0,         0,         0 },
    /* Air   */ {        0,         0,         0, 127500000UL,         0 },
    /* MURS  */ {        0,         0,         0,         0, 153210000UL },
    /* Marine*/ {        0,         0,         0,         0, 159012500UL },
    /* GMRS  */ {        0,         0,         0,         0, 465137500UL },
    /* CB    */ {        0,         0,  27385000UL,  27185000UL,         0 },
  },
  { /* Region 3 (Asia-Pacific) — IARU R3 2024 */
    /* 160m  */ { 1815000UL,  1835000UL,  1920000UL,  1855000UL,         0 },
    /* 80m   */ { 3517500UL,  3573000UL,  3750000UL,         0,         0 },
    /* 60m   */ { 5360500UL,  5360500UL,  5359000UL,         0,         0 },
    /* 40m   */ { 7015000UL,  7074000UL,  7130000UL,         0,         0 },
    /* 30m   */ {10120000UL, 10140000UL,         0,         0,         0 },
    /* 20m   */ {14035000UL, 14090000UL, 14231000UL, 14286000UL,         0 },
    /* 17m   */ {18084000UL, 18105000UL, 18139000UL,         0,         0 },
    /* 15m   */ {21035000UL, 21090000UL, 21300500UL,         0,         0 },
    /* 12m   */ {24905000UL, 24925000UL, 24960000UL,         0,         0 },
    /* 10m   */ {28035000UL, 28110000UL, 28660000UL, 29100000UL, 29600000UL },
    /* 6m    */ {50050000UL, 50300000UL, 50200000UL,         0, 52525000UL },
    /* 2m    */ {144050000UL,144900000UL,144200000UL,        0,146500000UL },
    /* 1.25m */ {222075000UL,223580000UL,222100000UL,        0,223500000UL },
    /* 70cm  */ {432085000UL,        0, 432100000UL,         0,433500000UL },
    /* 33cm  */ {902100000UL,        0, 902100000UL,         0,927500000UL },
    /* 23cm  */ {1296100000UL,       0,1296100000UL,         0,1294500000UL },
    /* LoRa433*/{        0, 433920000UL,         0,         0,         0 },
    /* LoRa868*/{        0, 866500000UL,         0,         0,         0 },
    /* LoRa915*/{        0, 915000000UL,         0,         0,         0 },
    /* Air   */ {        0,         0,         0, 127500000UL,         0 },
    /* MURS  */ {        0,         0,         0,         0, 153210000UL },
    /* Marine*/ {        0,         0,         0,         0, 159012500UL },
    /* GMRS  */ {        0,         0,         0,         0, 465137500UL },
    /* CB    */ {        0,         0,  27385000UL,  27185000UL,         0 },
  },
};

static const char *const dt_mode_names[DT_MODE_COUNT] = {
  "BAND", "CW", "DIGITAL", "SSB", "AM", "FM"
};
static const char *const dt_itu_names[4] = { "Region 2", "Region 1", "Region 2", "Region 3" };

const char *dt_mode_name(int mode) {
  if (mode < 0 || mode >= DT_MODE_COUNT) return dt_mode_names[DT_MODE_BAND];
  return dt_mode_names[mode];
}

const char *dt_itu_name(int region) {
  if (region < DT_ITU_R1 || region > DT_ITU_R3) region = DT_ITU_R2;
  return dt_itu_names[region];
}

static int dt_itu_table(void) {
  if (dt_itu == DT_ITU_R1) return 0;
  if (dt_itu == DT_ITU_R3) return 2;
  return 1;
}

freq_t dt_band_lo(int b) {
  if (b < 0 || b >= DT_BAND_COUNT) return 0;
  for (unsigned i = 0; i < sizeof dt_edge_ov / sizeof dt_edge_ov[0]; i++)
    if (dt_edge_ov[i].band == (uint8_t)b && dt_edge_ov[i].region == (uint8_t)dt_itu)
      return dt_edge_ov[i].lo;
  return dt_bands[b].lo;
}

freq_t dt_band_hi(int b) {
  if (b < 0 || b >= DT_BAND_COUNT) return 0;
  for (unsigned i = 0; i < sizeof dt_edge_ov / sizeof dt_edge_ov[0]; i++)
    if (dt_edge_ov[i].band == (uint8_t)b && dt_edge_ov[i].region == (uint8_t)dt_itu)
      return dt_edge_ov[i].hi;
  return dt_bands[b].hi;
}

freq_t dt_band_center(int b) {
  freq_t lo = dt_band_lo(b), hi = dt_band_hi(b);
  return lo + (hi - lo) / 2;
}

void dt_mode_apply(void);   // below (nanovna.h declares it; the simulators stub that header)

void dt_itu_apply(int region) {
  if (region < DT_ITU_R1 || region > DT_ITU_R3) region = DT_ITU_R2;
  dt_itu = (int8_t)region;
  dt_mode_apply();
}

freq_t dt_mode_target(int band, int mode) {
  if (band < 0 || band >= DT_BAND_COUNT) return 0;
  if (mode <= DT_MODE_BAND || mode >= DT_MODE_COUNT)
    return dt_band_center(band);
  return dt_mode_hz[dt_itu_table()][band][mode - 1];
}

void dt_mode_apply(void) {
  if (dt_band < 0) { dt_target_freq = 0; return; }
  if (dt_mode < DT_MODE_BAND || dt_mode >= DT_MODE_COUNT) dt_mode = DT_MODE_BAND;
  freq_t f = dt_mode_target(dt_band, dt_mode);
  if (!f) { dt_mode = DT_MODE_BAND; f = dt_mode_target(dt_band, DT_MODE_BAND); }
  dt_target_freq = f;
}

int dt_mode_cycle(int dir) {
  if (dt_band < 0) return dt_mode;
  int m = dt_mode;
  for (int i = 0; i < DT_MODE_COUNT; i++) {
    m += dir > 0 ? 1 : -1;
    if (m >= DT_MODE_COUNT) m = 0;
    if (m < 0) m = DT_MODE_COUNT - 1;
    if (dt_mode_target(dt_band, m)) { dt_mode = (int8_t)m; dt_mode_apply(); return dt_mode; }
  }
  dt_mode = DT_MODE_BAND;
  dt_mode_apply();
  return dt_mode;
}

