/* DipStick screens on AetherVNA. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
int  dt_active(void);
void dt_start(void);               /* takes over the screen and the sweep */
void dt_poll(void);                /* new sweep -> analyse; redraw if needed */
void dt_redraw(void);              /* draw the whole screen now (screen capture) */
void dt_mirror(int measurement);   /* the same for a mirror, the panel's redraw stays pending; measurement:
                                    * the antenna check screen even from a menu */
void dt_data(void);                /* print the reflection of the sweep on screen */
void dt_jog(int dir, int held);    /* dir -1 left, +1 right; held: >= 700 ms */
void dt_tap(int lx, int ly);       /* touch, in landscape pixels */
