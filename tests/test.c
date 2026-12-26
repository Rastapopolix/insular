/* cc -Isrc -fsanitize=address,undefined tests/test.c src/engine.c src/synth.c src/ui.c src/out.c src/run.c src/link.c && ./a.out */
#include "out.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void syn_boot(float,int16_t*);static int16_t mem[65536]; void syn_run(float*,float*,uint32_t,uint32_t,float);
void ui_map(int); void ui_key(int,int); void ui_btn(int,int); void ui_enc(int,int); void ui_draw(void);
extern int cur; extern uint8_t ev_cell[];
static char log_[60000]; static int t, bad, fuzz;
void host_midi(uint32_t p){if(fuzz)return;char b[32];sprintf(b,"%02X.%d.%d ",p>>8&255,p>>16&127,p>>24);strcat(log_,b);}
void link_byte(uint8_t);void link_run(void);static uint8_t sx[9000];static int sxn;
int host_sysex(const uint8_t*m,uint32_t n){memcpy(sx+sxn,m,n);sxn+=n;return 1;}int host_sysex_room(void){return 1;}
static void tell(const uint8_t*m,int n){for(int i=0;i<n;i++)link_byte(m[i]);link_run();}
static void out(int c,int ty,int m,int v){(void)ty;(void)m;(void)v;char b[32];sprintf(b,"%d:%d,%d ",t,c%16,c/16);strcat(log_,b);}
static cell_t*put(int x,int y,int ty,int p){cell_t*c=&M.c[y*16+x];cell_init(c,ty);c->ports=p;return c;}
static void is(const char*n,const char*w){int ok=!strcmp(log_,w);printf("%s %s\n",ok?"ok  ":"FAIL",n);if(!ok){printf("  got  %s\n  want %s\n",log_,w);bad=1;}}
static void run(int n){eng_rewind();log_[0]=0;for(t=0;t<n;t++)eng_step(out);}
static void ms(int n){for(n=n*441/320;n>0;n--)run_block(32);}
static void crow(void){uint8_t b[65];uint32_t n;log_[0]=0;while((n=crow_take_(b,64))){b[n]=0;strcat(log_,(char*)b);}}
int main(void){
  static float L[512],R[512]; int i,j; float pk=0; cell_t*c;
  map_clear();put(0,0,1,E_)->rate=16;put(3,0,3,W_|E_);put(7,0,3,W_);run(20);is("distance is time","2:3,0 6:7,0 18:3,0 ");
  M.c[0].late=3;run(12);is("LATE","5:3,0 9:7,0 ");
  map_clear();put(0,0,1,E_)->rate=99;put(4,0,1,W_)->rate=99;put(6,0,3,W_);run(9);is("head-on signals end","");
  map_clear();put(0,0,1,E_)->rate=99;put(3,0,3,N_);run(9);is("a closed port is a wall","");
  map_clear();put(0,1,1,E_)->rate=4;put(2,1,2,N_|S_);put(4,1,3,W_);put(2,3,3,N_);put(2,0,1,S_)->rate=99;run(9);is("gate: a shut side turns it","2:2,3 3:4,1 7:4,1 ");
  map_clear();put(0,0,1,E_)->rate=99;put(2,0,5,W_);put(5,5,5,E_);put(7,5,3,W_);put(9,3,5,E_)->net=2;put(11,3,3,W_);run(9);is("bridge, same net only","3:7,5 ");
  syn_boot(44100,mem);run_boot(44100);out_boot();
  /* one cell, 60 BPM: a 16th = 250 ms */
#define ONE(ty,o,k) map_clear();M.bpm=60;run_block(32);put(0,0,1,E_)->rate=99;c=put(1,0,ty,W_);c->note[0]=c->note[1]=5;c->out=o;c->och=k;c->len=2;c->vel=127
  ONE(3,O_MIDI,3);M.mclk=0;log_[0]=0;run_cmd(C_PLAY);ms(400);is("MIDI on (ch 3, C4)","92.48.127 ");log_[0]=0;ms(200);is("MIDI off after LEN 2 = 500 ms","82.48.0 ");run_cmd(C_PLAY);ms(5);
  ONE(3,O_MIDI,3);M.mclk=1;log_[0]=0;run_cmd(C_PLAY);ms(200);run_cmd(C_PLAY);ms(5);is("clock: start, 5 pulses, stop, note let go","FA.0.0 F8.0.0 92.48.127 F8.0.0 F8.0.0 F8.0.0 F8.0.0 82.48.0 FC.0.0 ");
  ONE(3,O_CROW,CR_12);M.scale=5;ms(30);crow();is("no crow: nothing kept for it","");
  crow_here=1;ms(30);crow();is("crow used: its script stops","crow.reset()\n");
  run_cmd(C_PLAY);ms(20);crow();is("crow 1/2: pitch, then a pulse","output[1].volts=0 output[2].action=pulse(0.01,5) output[2]()\n");
  run_cmd(C_PLAY);ms(5);run_cmd(C_PLAY);ms(20);crow();is("  again: no need to set the pulse up","output[1].volts=0 output[2]()\n");run_cmd(C_PLAY);ms(5);
  c->och=CR_34E;run_cmd(C_PLAY);ms(20);crow();is("crow 3/4E: an envelope as long as LEN","output[3].volts=0 output[4].action=ar(0.002,0.5,5) output[4]()\n");run_cmd(C_PLAY);ms(5);
  c->och=CR_T1;run_cmd(C_PLAY);ms(20);crow();is("crow TR1","output[1].action=pulse(0.01,5) output[1]()\n");run_cmd(C_PLAY);ms(5);
  c->out=O_JF;c->och=0;ms(30);crow();is("Just Friends: synth mode","ii.pullup(true) ii.jf.mode(1)\n");
  c->note[0]=7;run_cmd(C_PLAY);ms(20);crow();is("JF note","ii.jf.play_voice(1,0.417,5)\n");ms(600);crow();is("JF let go after LEN","ii.jf.play_voice(1,0,0)\n");run_cmd(C_PLAY);ms(5);
  c->out=O_WS;c->och=2;ms(30);crow();is("W/: JF back to its jacks, W/ plucked","ii.jf.play_voice(0,0,0) ii.jf.mode(0)\nii.pullup(true) ii.wsyn.ar_mode(1)\n");
  run_cmd(C_PLAY);ms(20);crow();is("W/ note","ii.wsyn.play_voice(2,0.417,5)\n");run_cmd(C_PLAY);ms(5);
  c->out=O_MIDI;c->och=1;M.mclk=0;M.cin=1;ms(30);crow();is("IN 1 on CLK","input[1].mode('change',1,0.1,'rising')\n");
  log_[0]=0;run_cmd(C_PLAY);ms(900);is("  waits for crow's clock","");
  crow_in_((const uint8_t*)"^^change(1,1)\n\r^^stre",21);ms(5);is("  an edge is a step","90.53.127 ");
  M.cin=0;run_cmd(C_PLAY);ms(30);crow();M.cclk=4;ms(30);crow();run_cmd(C_PLAY);ms(300);crow();is("CCLK: a pulse a step on OUT 4","output[4].action=pulse(0.01,5) output[4]()\noutput[4]()\n");run_cmd(C_PLAY);ms(5);M.cclk=0;
  /* MIDI clock in at 120 BPM (20.8 ms a pulse), our own BPM 60 */
  ONE(3,O_MIDI,1);M.c[0].rate=2;c->len=1;M.mclk=1;log_[0]=0;run_start_in(1);{int now=1000;for(i=0;i<25;i++){run_pulse_in(now);ms(21);now+=21;}}
  {int on=0;char*q=log_;while((q=strstr(q,"90."))){on++;q++;}printf("%s follows MIDI clock: %d notes in 5 steps, none sent back\n",on==3&&!strstr(log_,"F8")?"ok  ":"FAIL",on);if(on!=3||strstr(log_,"F8"))bad=1;}
  run_stop_in();
  {static uint8_t f[9000];static map_t was;int n,k;const uint8_t ask[]={0xF0,0x7D,'I','N',1,0xF7},take[]={0xF0,0x7D,'I','N',3,0xF7};
   ui_map(1);run_block(32);was=M;sxn=0;tell(ask,6);n=sxn;memcpy(f,sx,n);int nc=f[5];
   printf("%s the map read over USB: %d chunks\n",n==7+nc*71&&nc==49?"ok  ":"FAIL",nc);if(n!=7+nc*71)bad=1;
   ui_map(3);sxn=0;for(k=0;k<nc;k++){uint8_t*q=f+7+71*k;q[4]=2;tell(q,71);}tell(take,6);
   int ok=sx[sxn-2]==0&&sx[sxn-3]==0x13&&!memcmp(&was,&M,sizeof M);printf("%s  sent back: the same map\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   ui_btn(B_FX,1);ok=M.home==3;printf("%s  UNDO takes it back\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   for(k=1;k<nc;k++)tell(f+7+71*k,71);tell(take,6);ok=sx[sxn-2]==1&&M.home==3;printf("%s  one with a part missing is refused\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   map_t junk;for(k=0;k<20000;k++){for(i=0;i<(int)sizeof junk;i++)((uint8_t*)&junk)[i]=rand();junk.ver=2;if(k%100==0){ui_take(&junk);run_cmd(k%200?C_PLAY:C_STEP);ui_draw();}run_block(32);}
   puts("ok     damaged maps are made safe");if(playing){run_cmd(C_PLAY);run_block(32);}}
  {extern uint8_t fb[];static uint8_t was[14400];int k,ok,moved=0,boat=0;  /* the landmarks and SHORE */
   ui_map(0);M.cin=0;cur=2*16+3;for(k=0;k<60;k++)ui_draw();ok=fb[21*120+90]!=1;ev_cell[cur]=8;ui_draw();ok=ok&&fb[21*120+90]==1;for(k=0;k<40;k++)ui_draw();ok=ok&&fb[21*120+90]!=1;
   printf("%s the lantern: dark, lit as a signal passes, dark again\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   for(k=0;k<3;k++)ui_btn(B_GLO,1);ui_draw();memcpy(was,fb,14400);ui_draw();ok=!memcmp(was,fb,14400)&&fb[58*120+60]==1;printf("%s SHORE: still while stopped\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   run_cmd(C_PLAY);for(k=0;k<200;k++){ms(33);ui_draw();moved+=memcmp(was,fb,14400)!=0;for(i=62;i<96;i++)for(j=40;j<60;j++)if(fb[i*120+j]==1&&fb[i*120+j+1]==1&&fb[i*120+j+2]==1&&fb[i*120+j+3]==1&&fb[i*120+j+4]==1&&fb[i*120+j+5]==1)boat++;}
   run_cmd(C_PLAY);run_block(32);ok=moved>50&&boat;printf("%s  playing, the signals walk it, and one crosses by boat\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   {static const char*const SUN[15]={"       #       ","       #       ","               ","   # ##### #   ","    ##   ##    ","   ##     ##   ","   #       #   ","## #       # ##","   #       #   ","   ##     ##   ","    ##   ##    ","   # ##### #   ","               ","       #       ","       #       "};   /* LANDSCAPE's, as its own code draws it */
    int x,y,a,b,at=0,moon=0,fish=0,air=0,runs=0;
    gen=208;M.ink=6;ui_draw();for(y=10;y<40;y++)for(x=0;x<105;x++){for(ok=1,a=0;a<15&&ok;a++)for(b=0;b<15;b++)if((fb[(y+a)*120+x+b]==1)!=(SUN[a][b]=='#')){ok=0;break;}at+=ok;}
    printf("%s  on paper Tessera's sun, cell for cell\n",at==1?"ok  ":"FAIL");if(at!=1)bad=1;
    M.ink=0;ui_draw();for(y=17;y<30;y++)for(x=50;x<70;x++)moon+=fb[y*120+x]==1;ok=moon>40&&moon<75;printf("%s  on black the moon in its place\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
    for(k=0;k<60;k++)ui_draw();for(k=0;k<2000;k++){memcpy(was,fb,14400);ui_draw();a=memcmp(was,fb,14400)!=0;if(a){fish++;if(!air)runs++;}air=a?48:air?air-1:0;}
    ok=runs==1&&fish>20&&fish<80;printf("%s  a long quiet: the fish, once (%d frames, %d jump)\n",ok?"ok  ":"FAIL",fish,runs);if(!ok)bad=1;
    ui_map(3);gen=208;for(k=0;k<60;k++)ui_draw();for(a=0,y=87;y<97;y++)for(x=0;x<120;x++)a+=fb[y*120+x]==2;ok=a>30;printf("%s  an empty city: the pine on its island\n",ok?"ok  ":"FAIL");if(!ok)bad=1;ui_map(0);gen=0;}
   {uint16_t ui_pal(int);int n=0;ui_btn(B_GLO,1);ui_btn(B_GLO,1);for(k=0,ok=M.ink==0;k<12;k++){n+=ui_pal(0)!=0;ok=ok&&ui_pal(1)!=ui_pal(0)&&ui_pal(2)!=ui_pal(1)&&ui_pal(3)!=ui_pal(2);ui_enc(K_PRESETS,1);}ok=ok&&n==6&&M.ink==0;
    ui_enc(K_PRESETS,-1);ok=ok&&M.ink==11;{map_t m=M;ui_take(&m);ok=ok&&M.ink==11;}ui_enc(K_PRESETS,1);printf("%s twelve inks, six of them on paper\n",ok?"ok  ":"FAIL");if(!ok)bad=1;ui_btn(B_GLO,1);ui_btn(B_GLO,1);}
   {map_t m=M;ui_enc(K_1,3);ui_enc(K_4,2);ok=!memcmp(&m,&M,sizeof m);}ui_btn(B_GLO,1);printf("%s  its knobs change nothing\n",ok?"ok  ":"FAIL");if(!ok)bad=1;}
  {static const uint32_t T[]={0xFF9028,0xF0F0F0,0x60FF80,0x88C0FF,0xC096FF,0xFFB0D8,0x643C08,0,0x105422,0x1E328C,0x642882,0x8C102E};uint16_t ui_pal(int);int k,ok=1;uint8_t was=M.ink;  /* Tessera's inks */
   for(k=0;k<12;k++){uint32_t c=T[k];M.ink=k;ok&=ui_pal(1)==(uint16_t)((c>>19&31)<<11|(c>>10&63)<<5|(c>>3&31))&&ui_pal(0)==(k<6?0:0xEF5B);}M.ink=was;printf("%s every ink is one of Tessera's, on its black or its paper\n",ok?"ok  ":"FAIL");if(!ok)bad=1;}
  fuzz=1;ui_map(0);srand(1);
  {extern uint8_t fb[];int k,ok,n0=0,n1=0;map_t m;   /* PRESETS and ALGORITHM are the map's two axes; SELECT picks */
   ui_map(0);cur=2*16+3;m=M;ui_enc(K_PRESETS,2);ok=cur==2*16+5;ui_enc(K_ALGO,3);ok=ok&&cur==5*16+5;ui_enc(K_PRESETS,99);ui_enc(K_ALGO,99);ok=ok&&cur==127&&!memcmp(&m,&M,sizeof m);
   cur=2*16+3;ui_enc(K_SELECT,1);ok=ok&&cur==2*16+3&&M.c[cur].type==T_COURT;ui_enc(K_SELECT,-1);ok=ok&&M.c[cur].type==T_BELL;
   ui_btn(B_GLO,1);ui_enc(K_PRESETS,1);ok=ok&&M.ink==1&&M.home==0;ui_enc(K_PRESETS,-1);ui_enc(K_SELECT,1);ok=ok&&M.home==1;for(k=0;k<3;k++)ui_btn(B_GLO,1);
   printf("%s PRESETS across, ALGORITHM down, SELECT the kind of cell; on CITY SELECT the map, PRESETS the ink\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   ui_map(0);cur=2*16;for(k=0;k<60;k++)ui_draw();for(i=15;i<23;i++)for(j=80;j<102;j++)n0+=fb[i*120+j]==1;ev_cell[cur]=8;ui_draw();for(i=15;i<23;i++)for(j=80;j<102;j++)n1+=fb[i*120+j]==1;
   ok=!n0&&n1>20;for(k=0;k<40;k++)ui_draw();for(n1=0,i=15;i<23;i++)for(j=80;j<102;j++)n1+=fb[i*120+j]==1;ok=ok&&!n1;
   printf("%s the fountain: its water leaps as a signal leaves, and drops back\n",ok?"ok  ":"FAIL");if(!ok)bad=1;}
  for(i=0;i<300000;i++){int r=rand()%20;if(r<8)ui_key(rand()%27,1);else if(r<13){int b=rand()%14;ui_btn(b,1);if(rand()%8)ui_btn(b,0);}else ui_enc(rand()%7,rand()%9-4);
    if(i%7==0)crow_here=rand()%9>0;if(i%50==0)run_pulse_in(i);if(i%3==0)run_block(32*(1+rand()%200));if(i%5==0){uint8_t b[64];crow_take_(b,64);}if(i%40==0)ui_draw();
    if(i%200==0){syn_run(L,R,512,20000,.9f);for(j=0;j<512;j++){float a=L[j]<0?-L[j]:L[j];if(a>pk)pk=a;if(!(a<=1.01f)){puts("FAIL audio");return 1;}}}
    if(cur<0||cur>127){puts("FAIL cursor");return 1;}}
  printf("ok   300000 random moves, peak %.2f, map_t %zu B\n",pk,sizeof(map_t));
  puts(bad?"FAILED":"all passed");return bad;}
