// The QR code of the project page, shown on the About screen
// GPL v3 or later, same as NanoVNA-D.
#pragma once
#include <stdint.h>

typedef struct {
  const uint8_t *bits;   // rows of 1-bit modules, MSB first, 1 = dark
  uint8_t n;             // modules per side
  uint8_t stride;        // bytes per row
} dt_qr_t;

extern const dt_qr_t dt_qr_site;     // https://busha.github.io/MafiaVNA64/
