/* Which flash slot a new calibration goes to. Plain C with no hardware in it, so the host
 * simulator (sim/) tests the very code the firmware runs. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>

typedef struct {
    uint8_t ok;        /* the slot holds a valid record */
    uint8_t same;      /* ... of a calibration made for the very sweep being saved */
    uint32_t seq;      /* written when: bigger is newer; 0 for a record from an older firmware */
} slot_cand_t;

/* 1. the slot that holds this sweep's calibration: replaced, so a range never takes two slots;
 * 2. else a free slot, lowest number first;
 * 3. else the oldest slot (lowest seq, lowest number on a tie). */
static inline int slot_pick(const slot_cand_t *c, int n)
{
    for (int i = 0; i < n; i++) if (c[i].ok && c[i].same) return i;
    for (int i = 0; i < n; i++) if (!c[i].ok) return i;
    int best = 0;
    for (int i = 1; i < n; i++) if (c[i].seq < c[best].seq) best = i;
    return best;
}
