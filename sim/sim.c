#include <stdio.h>
#include <math.h>
#include <string.h>
#include <assert.h>
#include "vna.h"
#include "lcd.h"
#include "dt_port.h"
#include "dt_gfx.h"
sweep_cfg_t sweep_cfg={50000,900000000,101};
point_t pts[POINTS_MAX]; volatile uint8_t sweep_running; uint32_t sweep_count;
uint16_t adc_buf[4*(SEG_N+300)];
static uint8_t std_temp_bits, cal_temp_restored; static float std_temp[8];
uint8_t temp_comp; float temp_lagged_mv(void){return 0;} static cpx temp_correct(float f,cpx g){(void)f;return g;}
void service(void){}
float c_abs(cpx a){return sqrtf(c_abs2(a));}
#include "cal.inc"
static uint16_t fb[320][480];
/* the console, for `remote data` */
static char out[20000]; static int nout;
void con_putc(char c){ if(nout<(int)sizeof out-1) out[nout++]=c, out[nout]=0; }
void con_puts(const char*s){ while(*s) con_putc(*s++); }
void con_udec(uint32_t v){ char b[12]; sprintf(b,"%u",v); con_puts(b); }
void con_float(float v,int d){ char b[32]; sprintf(b,"%.*f",d,v); con_puts(b); }
static const char*data(void){ nout=0; out[0]=0; dt_data(); return out; }
static int lines(const char*s){ int n=0; while(*s) n+=*s++=='\n'; return n; }
void vna_restart(void){}
uint8_t vna_fast;
/* the part on PORT 1, seen through an imperfect bridge */
static int part;           /* 0 open, 1 short, 2 load, 3 antenna */
static cpx truth(double f){
  if(part==0) return c_mk(1,0); if(part==1) return c_mk(-1,0); if(part==2) return c_mk(0,0);
  double c=5.78e9, R=58, L=R*14/(2*M_PI*c), C=1/(pow(2*M_PI*c,2)*L), X=2*M_PI*f*L-1/(2*M_PI*f*C);
  double d=(R+50)*(R+50)+X*X; return c_mk(((R-50)*(R+50)+X*X)/d,(X*(R+50)-(R-50)*X)/d); }
static cpx bridge(cpx g,double f){ double p=f*2e-9; cpx e00=c_mk(0.12,0.05), e11=c_mk(0.1,-0.08), tr=c_mk(0.6*cos(p),0.6*sin(p));
  return c_add(e00, c_div(c_mul(tr,g), c_sub(c_mk(1,0), c_mul(e11,g)))); }
static void measure(void){ for(int i=0;i<sweep_cfg.points;i++){ double f=sweep_cfg.start+(double)(sweep_cfg.stop-sweep_cfg.start)*i/(sweep_cfg.points-1);
  pts[i].s11=bridge(truth(f),f); pts[i].s21=c_mk(0,0);} }
int sweep_once(void){ measure(); sweep_count++; return sweep_cfg.points; }
void lcd_blit(int x,int y,int w,int h,const uint16_t*p){ assert(x>=0&&y>=0&&x+w<=480&&y+h<=320);
  for(int j=0;j<h;j++)for(int i=0;i<w;i++) fb[y+j][x+i]=p[j*w+i]; }
static void sweep(void){ int p=part; part=3; sweep_once(); part=p; dt_poll(); assert(!dt_gfx_overflow()); }
static void shot(const char*n){ FILE*f=fopen(n,"wb"); fprintf(f,"P6 320 480 255\n");
  for(int y=0;y<480;y++)for(int x=0;x<320;x++){uint16_t c=fb[319-x][y];
    unsigned char p[3]={(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31}; fwrite(p,1,3,f);} fclose(f); }
static void tap_p(int x,int y){ dt_tap(y,319-x); dt_poll(); }
static void jog(int d,int h){ dt_jog(d,h); dt_poll(); }
static void check_swr(void){ cpx g[6]; assert(!cal_terms_get(50,g)); }
static void menu(int i){ tap_p(160,22+i*62+30); }                        /* settings, calibration done, save? */
static void mm(int i){ tap_p(160, i ? 22+46+i*62+30 : 22+54); }             /* main menu: a taller first row */
static void wizard(void){ part=0; jog(1,1); part=1; jog(1,1); part=2; jog(1,1); assert(cal_on); }
int usb, saved; int nslots(void), slotok(int n);
/* our settings sector: { en, opt, 3 x (lo, hi) } */
static unsigned short keep[7]={0x0101,1234,1300,0,0,0,0}; static int kept;     /* an older build's sector (no layout bit), one custom range */
int dt_store_load(void*p,int n){assert(n==sizeof keep); memcpy(p,keep,n); return 0;}
int dt_store_save(const void*p,int n){assert(n==sizeof keep); memcpy(keep,p,n); kept++; return 0;}
int main(void){
  dt_start(); dt_poll();
  mm(0); sweep(); jog(1,1); wizard();      /* all frequencies */
  shot("done.ppm"); assert(sweep_cfg.points==401);
  assert(!strcmp(data(),"no data\r\n"));                           /* the sweep holds calibration parts */
  menu(1); shot("ask.ppm"); assert(saved==0);
  menu(0); assert(saved==0);                                      /* No */
  menu(1); menu(1); assert(saved==1); shot("saved.ppm");
  menu(0); sweep(); shot("all.ppm"); assert(sweep_cfg.points==401);
  jog(-1,1); mm(0); shot("fresh.ppm");                          /* same range again: "sweeping", not the old data */
  sweep(); { uint64_t s0=sweep_cfg.start, e0=sweep_cfg.stop; tap_p(100,162); assert(sweep_cfg.start==s0 && sweep_cfg.stop==e0); }   /* a tap on a "works here" row changes nothing */
  jog(-1,1); mm(2); sweep(); shot("chan_uncal.ppm"); jog(1,1); shot("wiz.ppm"); jog(-1,1); sweep();           /* coarse cal must not be reused */
  jog(1,1); wizard(); menu(0); sweep(); shot("chan.ppm");
  jog(-1,1); shot("menu.ppm"); mm(1); shot("rcal.ppm"); jog(-1,1); mm(2); sweep();
  jog(-1,1); mm(4); shot("settings.ppm"); usb=1; dt_poll(); shot("usb.ppm");
  menu(2); shot("about.ppm"); jog(1,0); jog(1,1); tap_p(40,470); shot("back.ppm");   /* About and back */
  int n=kept; assert(keep[1]==1234);
  menu(0); assert(kept==n+1 && (keep[0]&0x0FFF)==0x0200);         /* language saved (Ukrainian); bit 1: the 7-slot layout */
  assert(keep[1]==1234 && keep[2]==1300);                         /* custom range survives load and calibration */
  menu(0); assert(kept==n+2 && (keep[0]&0x0FFF)==0x0201);         /* and back to English */
  menu(1); assert(kept==n+2); jog(-1,1);                          /* battery: nothing to save */
  mm(1); shot("ranges.ppm");
  tap_p(160,22+2*38+19); assert((keep[0]>>12)==3);                              /* the chosen range is saved */
  /* every range keeps its own calibration in its own slot; opening a range brings it back */
  { int base = nslots(); uint64_t cs, ce; int cn;
    jog(1,1); wizard(); menu(1); menu(1);                        /* calibrate this range, save */
    assert(nslots() == base + 1 && slotok(2) && !cal_range(&cs, &ce, &cn));   /* range 2 (1-2 GHz) goes to slot 2 */
    uint64_t s1 = cs, e1 = ce;
    menu(0); sweep(); jog(1,0); sweep();                         /* continue, next range */
    jog(1,1); wizard(); menu(1); menu(1);                        /* calibrate it, save: its own slot */
    assert(nslots() == base + 2 && slotok(3) && !cal_range(&cs, &ce, &cn));   /* range 3 to slot 3 */
    uint64_t s2 = cs, e2 = ce; assert(s2 != s1 || e2 != e1);
    menu(0); sweep(); jog(-1,0); sweep();                        /* back: recalled from its slot */
    assert(!cal_range(&cs, &ce, &cn) && cs == s1 && ce == e1 && sweep_cfg.start == s1);
    shot("recalled.ppm");
    jog(1,0); sweep();
    assert(!cal_range(&cs, &ce, &cn) && cs == s2 && ce == e2);
    jog(1,1); wizard(); menu(1); menu(1); assert(nslots() == base + 2);   /* again: the same slot, not a third */
    /* the 5.8 GHz channel table is calibrated on 4.90-6.30 GHz: one slot, and the table is covered by it */
    menu(0); sweep(); jog(-1,1); mm(2); sweep();
    jog(1,1); wizard(); menu(1); menu(1);
    assert(nslots() == base + 3 && slotok(4) && !cal_range(&cs, &ce, &cn) && cs == 4900000000ull && ce == 6300000000ull && cn == 201);
    menu(0); sweep(); assert(sweep_cfg.start == 4950000000ull && cal_on); check_swr();
    jog(-1,1); mm(1); tap_p(160,22+4*38+19); sweep(); usb=0; dt_poll(); shot("check.ppm");   /* 4.90-6.30 GHz, its calibration brought back */
    assert(!strncmp(data(),"data 4900000000 6300000000 201 1\r\n",34) && lines(out)==203);
    { static uint16_t was[320][480]; memcpy(was,fb,sizeof fb); jog(-1,1); shot("menu_now.ppm"); dt_mirror(1);   /* from the menu */
      assert(!memcmp(was,fb,sizeof fb)); }                          /* draws the antenna check as it was */
    cal_reset(); assert(cal_range(&cs, &ce, &cn));                   /* as after power-on: nothing of it in memory ... */
    dt_start(); assert(!cal_range(&cs, &ce, &cn) && cs == 4900000000ull && cal_on);   /* ... the menu brings the range's calibration back */
  }
  puts("ALL PASSED"); return 0; }
float __ieee754_log10f(float x){return (float)log10((double)x);}
float __ieee754_atan2f(float y,float x){return (float)atan2((double)y,(double)x);}
float vbat_volts(void){return 3.9f;}
uint16_t tsc_read(uint8_t c){return 0;}
volatile uint32_t ms_ticks;

extern int usb, saved;
int usb_linked(void){return usb;}

/* flash slots 0-6 in memory: what store.c keeps, enough to test how the screens use them */
static struct { int ok; sweep_cfg_t cfg; uint8_t have; cpx a[3][POINTS_MAX], b[3][POINTS_MAX]; } slot[7];
int store_slot_info(int n, uint64_t *s, uint64_t *e, int *p, uint8_t *h)
{ if (n < 0 || n > 6 || !slot[n].ok) return -1;
  *s = slot[n].cfg.start; *e = slot[n].cfg.stop; *p = slot[n].cfg.points; *h = slot[n].have; return 0; }
int store_save(int n)
{ assert(n >= 0 && n <= 6 && sweep_cfg.points > 0);
  slot[n].ok = 1; slot[n].cfg = sweep_cfg; slot[n].have = 7;
  for (int k = 0; k < 3; k++) for (int i = 0; i < sweep_cfg.points; i++) assert(!cal_std_get(k, i, &slot[n].a[k][i], &slot[n].b[k][i]));
  saved++; return 0; }
int store_recall(int n)
{ if (n < 0 || n > 6 || !slot[n].ok) return -1;
  sweep_cfg = slot[n].cfg; cal_reset();
  for (int k = 0; k < 3; k++) for (int i = 0; i < sweep_cfg.points; i++) cal_std_put(k, i, slot[n].a[k][i], slot[n].b[k][i]);
  assert(!cal_solve1()); return 0; }
int slotok(int n) { return slot[n].ok; }
int nslots(void) { int c = 0; for (int n = 0; n < 7; n++) c += slot[n].ok; return c; }
