#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The site's pictures, drawn by the firmware's own code: docs/img/screen-*.png, the icon and the link preview."""
import pathlib, subprocess
from PIL import Image
R = pathlib.Path(__file__).resolve().parents[1]; B = R / "build"; B.mkdir(exist_ok=True)
C = r'''
#include "out.h"
#include "save.h"
#include <stdio.h>
void syn_boot(float,int16_t*,uint32_t);void ui_map(int);void ui_key(int,int);void ui_btn(int,int);void ui_enc(int,int);void ui_draw(void);uint16_t ui_pal(int);void ui_place(int,int);void ui_goto(int);
extern uint8_t fb[],host_on,host_wants,ui_day,ui_look; static int16_t mem[65536+16384];
void host_midi(uint32_t p){(void)p;} int host_sysex(const uint8_t*m,uint32_t n){(void)m;(void)n;return 1;} int host_sysex_room(void){return 1;}
const char ui_build[]="BUILD 5"; int sv_host_read(uint8_t*b){uint32_t i;for(i=0;i<SV_LEN;i++)b[i]=255;return 1;} int sv_host_write(const uint8_t*b){(void)b;return 1;}
static int day;
static void go(int ms){ui_day=day;for(ms=ms*441/320;ms>0;ms--){run_block(32);if(ms%20==0)ui_draw();}}
static void shot(const char*n){char p[99];int i;FILE*f;uint32_t c;ui_day=day;ui_draw();sprintf(p,day?"build/%s-day.ppm":"build/%s.ppm",n);f=fopen(p,"wb");fprintf(f,"P6 120 120 255\n");
 for(i=0;i<14400;i++){c=ui_pal(fb[i]);fputc((c>>11)*255/31,f);fputc((c>>5&63)*255/63,f);fputc((c&31)*255/31,f);}fclose(f);}
static void calm(void){int i;ui_day=day;for(i=0;i<60;i++)ui_draw();}
int main(int argc,char**argv){(void)argv;day=argc>1;   /* a second run, "day": the same, ORANGE on paper */
 syn_boot(44100,mem,sizeof mem);run_boot(44100);out_boot();own_boot();crow_here=1;{extern void ui_boot(void);ui_boot();for(int k=0;k<100;k++)ui_draw();}
 sv_boot();ui_map(0);calm();ui_goto(2*16+6);ui_btn(B_PLAY,1);go(3300);shot("screen-court");
 ui_btn(B_PLAY,1);go(20);ui_map(1);calm();ui_goto(3*16+7);ui_btn(B_PLAY,1);go(4200);shot("screen-gate");
 ui_btn(B_PLAY,1);go(20);ui_map(2);calm();ui_goto(16+9);ui_btn(B_PLAY,1);go(5200);shot("screen-bridge");
 ui_btn(B_PLAY,1);go(20);ui_map(0);calm();ui_goto(2*16);shot("screen-fountain");ui_goto(2*16+3);shot("screen-lantern");{int p=M.c[2*16+3].ports,q;M.c[2*16+3].ports=15;shot("m-l");M.c[2*16+3].ports=(uint8_t)p;q=M.c[2*16].ports;ui_goto(2*16);M.c[2*16].ports=15;calm();shot("m-f");M.c[2*16].ports=(uint8_t)q;ui_goto(2*16+3);calm();}{map_t k=M;ui_enc(K_3,7);ui_enc(K_4,6);calm();shot("screen-chance");M=k;}
 ui_btn(B_OCTU,1);calm();shot("screen-help");ui_enc(K_1,1);shot("help-knob");ui_btn(B_OCTU,0);
 ui_goto(4*16+10);shot("screen-open");
 ui_goto(2*16+6);ui_btn(B_ENV,1);ui_enc(K_1,3);calm();shot("screen-jf");ui_enc(K_1,-1);ui_enc(K_2,2);calm();shot("screen-crow");ui_enc(K_1,-2);ui_enc(K_2,1);calm();shot("screen-pad");ui_enc(K_2,5);shot("snd-drum");ui_enc(K_2,-5);ui_btn(B_ENV,1);ui_enc(K_4,4);calm();shot("screen-all");ui_enc(K_4,-4);ui_btn(B_ENV,1);ui_enc(K_1,2);
 ui_btn(B_ENV,1);{map_t k=M;ui_goto(2*16);ui_enc(K_3,1);calm();shot("screen-euclid");ui_enc(K_3,1);shot("m-turing");ui_enc(K_3,2);calm();shot("m-spin");M=k;ui_goto(2*16+3);ui_enc(K_SELECT,3);ui_enc(K_2,1);M.c[2*16+3].at=2;calm();shot("screen-well");M=k;}ui_goto(2*16+11);ui_btn(B_EDIT,1);ui_enc(K_ALGO,2);calm();shot("screen-carry");ui_btn(B_EDIT,1);
 ui_btn(B_GLO,1);calm();shot("screen-city");ui_enc(K_3,-9);shot("scale");ui_map(1);ui_btn(B_SAVE,1);ui_enc(K_SELECT,5);ui_map(2);ui_btn(B_SAVE,1);ui_enc(K_SELECT,1);ui_map(0);ui_btn(B_SAVE,1);calm();shot("screen-saved");ui_btn(B_GLO,1);ui_enc(K_2,-99);ui_enc(K_2,10);calm();shot("screen-scale");ui_enc(K_2,-10);ui_btn(B_GLO,1);ui_enc(K_1,8);calm();shot("screen-air");
 ui_btn(B_HOME,1);calm();ui_btn(B_HOME,0);calm();shot("screen-setup");for(int k=0;k<8;k++)ui_enc(K_1,1);ui_enc(K_2,1);{extern void ui_cc(int from,int cc,int v);static map_t was;was=M;ui_cc(0,41,88);calm();ui_cc(0,40,64);calm();shot("screen-faders");M=was;}ui_btn(B_OCTD,1);host_on=1;ui_enc(K_1,1);ui_enc(K_2,1);run_heard(0x90,60,99);crow_in_((const uint8_t*)"^^change(1,1)\n",14);calm();shot("screen-monitor");ui_btn(B_OCTD,1);ui_enc(K_1,-1);ui_enc(K_1,-1);ui_enc(K_2,1);for(int k=0;k<4;k++)ui_enc(K_1,1);{int w=M.c[2*16+3].out;M.c[2*16+3].out=O_CROW;M.c[2*16+3].och=CR_12;M.cclk=4;calm();shot("screen-wires");M.c[2*16+3].out=(uint8_t)w;M.cclk=0;}ui_btn(B_OCTD,1);host_on=0;for(int k=0;k<10;k++)ui_enc(K_1,1);ui_btn(B_OCTU,1);ui_btn(B_OCTU,0);calm();shot("about-words");ui_enc(K_1,1);shot("about-qr");ui_enc(K_1,1);shot("screen-about");ui_btn(B_HOME,1);ui_btn(B_HOME,0);
 ui_map(1);calm();ui_goto(3*16+7);ui_btn(B_PLAY,1);go(4200);for(ui_look=9;ui_look<13;ui_look++){char n[20];ui_draw();sprintf(n,ui_look==9?"screen-mosaic":"mosaic-%d",ui_look);shot(n);}ui_btn(B_PLAY,1);go(20);
 ui_map(0);for(int k=0;k<4;k++)ui_btn(B_GLO,1);ui_btn(B_PLAY,1);go(30200);for(ui_look=9;ui_look<13;ui_look++){char n[20];sprintf(n,"shore-%d",ui_look);shot(n);}ui_look=0;shot("screen-shore");
 ui_btn(B_PLAY,1);go(20);ui_map(0);ui_btn(B_GLO,1);ui_btn(B_GLO,1);ui_goto(2*16);ui_enc(K_3,5);ui_enc(K_4,3);calm();shot("screen-door");
 if(playing){ui_btn(B_PLAY,1);go(20);}ui_map(0);{extern uint8_t ui_test_page(void);static const uint8_t PL[7]={1,2,1,3,2,3,1},BR[7]={2,3,2,3,2,4,1};int k;for(k=1;k<=3;k++)if(!sv_used(k)){ui_map(k-1);sv_put(k,&M,1);}for(k=0;k<9&&ui_test_page()!=6;k++)ui_btn(B_GLO,1);for(k=0;k<7;k++)ch_rows[k]=(uint8_t)(PL[k]|BR[k]<<4);calm();ui_enc(K_4,1);ui_enc(K_1,3);ui_btn(B_PLAY,1);go(24000);calm();shot("screen-chain");ui_btn(B_PLAY,1);go(20);}
 ui_enc(K_4,-1);ui_btn(B_GLO,1);ui_map(1);calm();ui_goto(3*16+7);M.tide=TD_16;M.deep=2;ui_btn(B_PLAY,1);go(17600);shot("screen-tide");ui_btn(B_PLAY,1);go(20);
 ui_map(0);calm();ui_goto(2*16+11);cell_cargo_to(&M.c[2*16+11],1);ui_btn(B_ENV,1);ui_btn(B_ENV,1);calm();ui_btn(B_PLAY,1);go(1400);shot("screen-cargo");
 return 0;}
'''
(B / "screens.c").write_text(C)
subprocess.run(["gcc", "-w", "-O1", "-Isrc", "-o", "build/screens", "build/screens.c", *[f"src/{f}.c" for f in ("engine", "synth", "ui", "out", "run", "save", "link")]], cwd=R, check=True)
subprocess.run(["build/screens"], cwd=R, check=True)
subprocess.run(["build/screens", "day"], cwd=R, check=True)
for p in sorted(B.glob("screen-*.ppm")):
    Image.open(p).resize((240, 240), Image.NEAREST).quantize(8).save(R / "docs/img" / (p.stem + ".png"))
a, b = (Image.open(B / f"screen-{n}.ppm").resize((480, 480), Image.NEAREST) for n in ("court", "gate"))
og = Image.new("RGB", (1200, 630), (0, 0, 0)); og.paste(a, (90, 75)); og.paste(b, (630, 75)); og.quantize(16).save(R / "docs/img/og.png")
