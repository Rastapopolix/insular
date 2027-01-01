/* cc -Isrc -fsanitize=address,undefined tests/test.c src/engine.c src/synth.c src/ui.c src/out.c src/run.c src/save.c src/link.c && ./a.out */
#include "out.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
void syn_boot(float,int16_t*,uint32_t);static int16_t mem[65536+16384]; void syn_run(float*,float*,uint32_t,uint32_t,float,float,float);
void ui_map(int); void ui_boot(void); void ui_key(int,int); void ui_btn(int,int); void ui_enc(int,int); void ui_draw(void);
extern int cur; extern uint8_t ev_cell[],ui_look,ui_day,host_wants,fb[]; uint32_t ui_rgb(int);
static int inkd(int v){return ui_rgb(v)==ui_rgb(1);}   /* (a dot in the ink, whichever byte it is) */
extern uint8_t ui_test_page(void);extern uint8_t row_at(void);static void row(int r){int i;for(i=0;i<20;i++)ui_enc(K_1,-1);if(r<SU_HOST){for(i=0;i<20&&row_at()!=r;i++)ui_enc(K_1,1);return;}for(i=0;i<20&&row_at()!=SU_WIRES;i++)ui_enc(K_1,1);ui_enc(K_2,1);for(i=0;i<20&&row_at()!=r;i++)ui_enc(K_1,1);}
static void held(void){int k;ui_btn(B_HOME,1);for(k=0;k<15;k++)ui_draw();ui_btn(B_HOME,0);}
static char log_[60000]; static int t, bad, fuzz;
static int sg_on_; static void sg_put(uint32_t p);
void host_midi(uint32_t p){if(sg_on_){sg_put(p);return;}if(fuzz)return;if(strlen(log_)>50000)log_[0]=0;char b[32];sprintf(b,"%02X.%d.%d ",p>>8&255,p>>16&127,p>>24);strcat(log_,b);}
void link_byte(uint8_t);void link_run(void);static uint8_t sx[9000];static int sxn;
int host_sysex(const uint8_t*m,uint32_t n){memcpy(sx+sxn,m,n);sxn+=n;return 1;}int host_sysex_room(void){return 1;}
static void tell(const uint8_t*m,int n){for(int i=0;i<n;i++)link_byte(m[i]);link_run();}
static void out(int c,int ty,int m,int v){(void)ty;(void)m;(void)v;char b[32];sprintf(b,"%d:%d,%d ",t,c%16,c/16);strcat(log_,b);}
static cell_t*put(int x,int y,int ty,int p){cell_t*c=&M.c[y*16+x];cell_init(c,ty);c->ports=p;return c;}
static void is(const char*n,const char*w){int ok=!strcmp(log_,w);printf("%s %s\n",ok?"ok  ":"FAIL",n);if(!ok){printf("  got  %s\n  want %s\n",log_,w);bad=1;}}
static void run(int n){eng_rewind();log_[0]=0;for(t=0;t<n;t++)eng_step(out);}
static void ms(int n){for(n=n*441/320;n>0;n--)run_block(32);}
static void crow(void){uint8_t b[65];uint32_t n;log_[0]=0;while((n=crow_take_(b,64))){b[n]=0;strcat(log_,(char*)b);}}
const char ui_build[]="TEST";static uint8_t chip_[SV_LEN];static int wr;                     /* the sector */
int sv_host_read(uint8_t*b){memcpy(b,chip_,SV_LEN);return 1;}int sv_host_write(const uint8_t*b){memcpy(chip_,b,SV_LEN);wr++;return 1;}
static void yes(const char*n,int ok){printf("%s %s\n",ok?"ok  ":"FAIL",n);if(!ok)bad=1;}
static void any(cell_t*c,int ty){int k;cell_init(c,ty);c->ports=rand()&15;c->rate=1+rand()%64;c->late=rand()%c->rate;for(k=0;k<8;k++)c->note[k]=rand()%36;c->vel=1+rand()%127;c->size=1+rand()%8;c->walk=rand()%W_COUNT;c->net=1+rand()%8;c->out=O_MIDI;c->och=1+rand()%16;c->len=1+rand()%64;if(ty==T_FOUNT){c->net=1+rand()%F_COUNT;if(fount_(c)==F_TURING)for(k=0;k<8;k++)c->note[k]=rand();}if(ty==T_BELL&&rand()%2){c->late=rand()%36;c->walk=rand()%101;}fount_fit(c);}
/* what a map sounds like and shows: each cell's own values */
static int same(const map_t*a,const map_t*b){int i;if(memcmp((char*)a+1,(char*)b+1,9))return 0;for(i=0;i<128;i++){const cell_t*x=a->c+i,*y=b->c+i;if(x->type!=y->type||x->ports!=y->ports)return 0;
 if(x->type==T_FOUNT&&(x->rate!=y->rate||x->late!=y->late||fount_(x)!=fount_(y)||(fount_(x)&&x->vel!=y->vel)||(fount_(x)==F_TURING&&memcmp(x->note,y->note,8))))return 0;if(x->type==T_WELL&&(x->rate!=y->rate||x->late!=y->late))return 0;if(x->type==T_TUNNEL&&x->net!=y->net)return 0;
 if(x->type==T_BELL||x->type==T_COURT){if(memcmp(x->note,y->note,x->type==T_BELL?1:8)||x->vel!=y->vel||x->out!=y->out||x->och!=y->och||x->len!=y->len)return 0;if(x->type==T_BELL&&(x->late!=y->late||x->walk!=y->walk))return 0;if(x->type==T_COURT&&(x->size!=y->size||x->walk!=y->walk))return 0;}}return 1;}
static void gates(void){static map_t g;int k,ok;uint32_t n;
 memset(chip_,255,SV_LEN);ui_boot();for(k=0;k<1600;k++)ui_draw();map_clear();cell_init(&M.c[17],T_GATE);M.c[17].ports=11;sv_put(1,&M,1);sv_write();n=chip_[16];yes("a plain gate is saved as ever: no bytes of its own",chip_[32+1+chip_[32]+2]==0);
 for(k=1;k<GT_COUNT;k++){M.c[17].walk=k;sv_put(1,&M,1);sv_write();ok=sv_get(1,&g)&&g.c[17].walk==k&&g.c[17].ports==11&&chip_[16]==n+1;yes("  its mode is saved with the map",ok);}
 M.c[17].walk=99;g=M;ui_take(&g);yes("  a mode there isn't: ALL",M.c[17].walk==GT_ALL);
 cur=17;ui_enc(K_1,1);yes("KNOB 1 is MODE",M.c[17].walk==GT_TURNS&&M.c[17].ports==11);ui_enc(K_1,5);ui_enc(K_2,1);ui_enc(K_4,-1);yes("  to the end, and the others do nothing",M.c[17].walk==GT_CHANCE&&M.c[17].ports==11);ui_btn(B_SAVE,1);ui_btn(B_SAVE,0);yes("SAVE is its bottom port",M.c[17].ports==15);ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  FX: undone",M.c[17].ports==11&&M.c[17].walk==GT_CHANCE);ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  and MODE",M.c[17].walk==GT_ALL);
 M.c[17].walk=2;cell_turn(&M.c[17],T_COURT);ok=M.c[17].walk==0;M.c[17].walk=W_DRUNK;cell_turn(&M.c[17],T_GATE);yes("made a court and back: its mode is not a WALK",ok&&M.c[17].walk==0);map_clear();memset(chip_,255,SV_LEN);cur=0;ui_boot();run_block(32);for(k=0;k<1600;k++)ui_draw();run_block(32);}
static void saves(void){static map_t a[9],g;int i,k,n,fine=1;uint8_t keep[SV_LEN];
 memset(chip_,255,SV_LEN);sv_boot();yes("saving: an erased sector is empty",!sv_free()==0&&sv_free()==1&&!sv_last());
 for(n=1;n<=8;n++){map_clear();for(i=0;i<128;i++)if(rand()%6==0)any(&M.c[i],1+rand()%(T_COUNT-1));M.bpm=40+n;M.root=n;a[n]=M;fine&=sv_put(n,&M,0)==SV_OK;}
 sv_write();sv_boot();for(n=1;n<=8;n++)fine&=sv_get(n,&g)&&same(&a[n],&g);yes("  eight maps kept and read back",fine&&sv_last()==8&&!sv_free());
 for(k=0;k<4000;k++){n=1+rand()%8;map_clear();for(i=0;i<128;i++)if(rand()%20<rand()%9)any(&M.c[i],1+rand()%(T_COUNT-1));{int r=sv_put(n,&M,0);if(r==SV_OK||r==SV_CLEARED||r==SV_NOTHING)a[n]=M;else fine&=r==SV_NOROOM;}
  if(k%10==0){sv_write();sv_boot();}for(i=1;i<=8;i++){if(sv_used(i))fine&=sv_get(i,&g)&&same(&a[i],&g);else{int j,c=0;for(j=0;j<128;j++)c+=a[i].c[j].type!=0;fine&=!c;}}}
 yes("  4000 saves over each other: the other maps untouched",fine);
 memset(chip_,255,SV_LEN);sv_boot();map_clear();for(i=0;i<128;i++)any(&M.c[i],T_COURT);a[1]=M;fine=sv_put(1,&M,0)==SV_OK&&sv_put(2,&M,0)==SV_NOROOM&&sv_get(1,&g)&&same(&a[1],&g)&&!sv_used(2);yes("  a full map fits; a second is refused, the first safe",fine);
 map_clear();yes("  an empty map clears the place",sv_put(1,&M,0)==SV_CLEARED&&!sv_used(1)&&!sv_last()&&sv_put(1,&M,0)==SV_NOTHING);
 put(0,0,T_FOUNT,E_);put(3,0,T_BELL,W_);sv_put(1,&M,0);sv_write();memcpy(keep,chip_,SV_LEN);
 for(k=0,fine=1;k<SV_LEN;k++){memcpy(chip_,keep,SV_LEN);chip_[k]^=1<<k%8;sv_boot();fine&=!sv_used(1);}yes("  any damaged bit: read as empty",fine);
 fine=sv_put(1,&M,0)==SV_OTHER&&!sv_used(1)&&sv_put(1,&M,1)==SV_OK;yes("  something else there: only over it when told to",fine);
 /* a cell of a later Insular (type 9) between two of ours, and a longer bell */
 {uint8_t*r=keep+32;static const uint8_t t[]={9,100,1,2,0,0,1,0,0,0, 0,0x12,2,8,0, 1,0x9F,4,1,2,3,4, 3,0x38,7,12,90,1,5,3,77,78};uint32_t c=~0u;int j;memset(r,255,SV_LEN-32);memcpy(r,t,sizeof t);keep[16]=sizeof t;keep[17]=0;
  for(k=0;k<SV_LEN;k++){c^=k>=8&&k<12?0:keep[k];for(j=0;j<8;j++)c=c&1?c>>1^0xEDB88320u:c>>1;}c=~c;for(k=0;k<4;k++)keep[8+k]=c>>8*k;memcpy(chip_,keep,SV_LEN);sv_boot();
  yes("  a later Insular's cell is left out, the rest read",sv_get(1,&g)&&g.c[0].type==T_FOUNT&&!g.c[1].type&&g.c[3].type==T_BELL&&g.c[3].note[0]==12&&g.c[3].len==3);
  keep[12]=2;c=~0u;for(k=0;k<SV_LEN;k++){c^=k>=8&&k<12?0:keep[k];for(j=0;j<8;j++)c=c&1?c>>1^0xEDB88320u:c>>1;}c=~c;for(k=0;k<4;k++)keep[8+k]=c>>8*k;memcpy(chip_,keep,SV_LEN);sv_boot();
  yes("  a later format is never written over",sv_put(1,&M,1)==SV_NEWER);}
 memset(chip_,255,SV_LEN);sv_boot();wr=0;}
/* a fountain's modes and the well: a lantern beside it hears them */
static char beat_[620];static int nb_,bs2;static void tap(int c,int ty,int m,int v){(void)ty;(void)m;(void)v;(void)c;if(c==bs2)beat_[nb_]='x';}
static void tap2(int c,int ty,int m,int v){(void)c;(void)ty;(void)m;(void)v;}
static const char*beats(int c,int n){bs2=c;memset(beat_,0,sizeof beat_);memset(beat_,'.',n);eng_rewind();for(nb_=0;nb_<n;nb_++)eng_step(tap);return beat_;}
static void modes(void)
{
  int i,k,n,ok;cell_t*f,*w;char a[200];map_t g;uint8_t b[8];
  map_clear();M.c[1*16+2].type=0;f=put(1,2,T_FOUNT,E_);put(2,2,T_BELL,W_);f->rate=8;
  beats(2*16+2,16);yes("a fountain, every 8",!strcmp(beat_,"x.......x......."));
  fount_mode(f,F_EUCLID);yes("EUCLID: 3 in 8",f->vel==3&&!strcmp(beats(2*16+2,16),"x..x..x.x..x..x."));f->vel=8;yes("  8 in 8: each step",!strcmp(beats(2*16+2,8),"xxxxxxxx"));f->rate=16;f->vel=5;for(i=n=0,beats(2*16+2,16);i<16;i++)n+=beat_[i]=='x';yes("  5 in 16: five",n==5);f->late=3;strcpy(a,beats(2*16+2,32));f->late=0;beats(2*16+2,32);yes("  LATE moves it along",!memcmp(a+3,beat_,29));
  fount_mode(f,F_TURING);f->vel=1;beats(2*16+2,64);for(i=16,ok=1;i<64;i++)ok&=beat_[i]==beat_[i-16];yes("TURING at 0: the same 16 steps, over and over",ok&&memchr(beat_,'x',16));memcpy(b,f->note,8);
  sv_put(1,&M,1);ok=sv_get(1,&g)&&!memcmp(g.c[2*16+1].note,b,8)&&g.c[2*16+1].net==F_TURING+1;yes("  saved with the map",ok);f->vel=101;beats(2*16+2,64);yes("  at 100: another",memcmp(f->note,b,2));
  fount_mode(f,F_RANDOM);f->rate=1;f->vel=50;for(i=n=0,beats(2*16+2,190);i<190;i++)n+=beat_[i]=='x';yes("RANDOM PORTS: about half",n>60&&n<130);f->vel=100;for(i=n=0,beats(2*16+2,90);i<90;i++)n+=beat_[i]=='x';yes("  at 100: always",n==90);
  put(1,1,T_BELL,S_);put(1,3,T_BELL,N_);f->ports=N_|E_|S_;fount_mode(f,F_SPIN);f->rate=2;yes("SPIN: north, east, south",!strcmp(beats(1*16+1,12),"x.....x.....")&&!strcmp(beats(2*16+2,12),"..x.....x...")&&!strcmp(beats(3*16+1,12),"....x.....x."));f->vel=2;yes("  and BACK",!strcmp(beats(1*16+1,12),"x.....x.....")&&!strcmp(beats(3*16+1,12),"..x.....x..."));
  map_clear();f=put(1,2,T_FOUNT,E_);f->rate=2;w=put(2,2,T_WELL,W_|E_);put(4,2,T_BELL,W_);yes("a WELL fills at 4",w->rate==4);beats(2*16+4,24);yes("  one in four gets through",!strcmp(beat_,"........x.......x......."));w->late=2;beats(2*16+4,24);yes("  POUR 3: three, a step apart",!strcmp(beat_,"........xxx.....xxx....."));
  w->ports=W_;yes("  no way out: nothing",!strchr(beats(2*16+4,40),'x'));w->ports=E_;yes("  shut: a wall",!strchr(beats(2*16+4,40),'x')&&!w->at);
  {int seen[128]={0},lo=200,hi=0,n1=0,n2=0,m,v;cell_t*l;map_clear();l=put(2,2,T_BELL,W_);l->note[0]=10;l->vel=100;bell_note(l,&m,&v);yes("a lantern: its note, as loud as it says",m==note_midi(10)&&v==100);
   l->late=5;l->walk=50;for(i=0;i<3000;i++){bell_note(l,&m,&v);seen[m]=1;if(v<lo)lo=v;if(v>hi)hi=v;}for(i=0;i<128;i++)n1+=seen[i];for(i=10;i<=15;i++)n2+=seen[note_midi(i)];yes("  RNGE 5: six notes of the scale, VARY 50: from half to whole",n1==6&&n2==6&&lo==50&&hi==100);l->note[0]=33;l->late=35;for(i=0,ok=1;i<999;i++){bell_note(l,&m,&v);ok&=m<=note_midi(35);}yes("  never past the top note",ok);
   l->out=O_MIDI;l->och=3;l->net=4;sv_put(1,&M,1);yes("  its device is saved with the map",sv_get(1,&g)&&cell_dev(&g.c[34])==3&&g.c[34].och==3);cell_turn(l,T_TUNNEL);yes("  made a bridge: on net 1",l->net==1);cell_turn(l,T_BELL);l->out=0;l->och=0;l->net=1;{uint8_t q[60],r[60];for(i=0;i<60;i++)q[i]=(uint8_t)(i*7);sv_links(q,53);yes("  the ports and the links beside the maps",sv_links_in(r,53)&&!memcmp(q,r,53));}l->late=9;l->walk=30;l->note[0]=8;sv_put(1,&M,1);yes("  saved with the map",sv_get(1,&g)&&g.c[34].late==9&&g.c[34].walk==30);cell_turn(l,T_COURT);yes("  made a court: it walks forward",l->walk==W_FWD&&!l->late);
   l->walk=W_DRUNK;l->size=5;for(i=k=0,ok=1,n1=0;i<2000;i++){int w=l->at;sig_t s={2,2,E_,0};(void)s;nsig=0;sig[nsig++]=(sig_t){1,2,E_,0};eng_step(tap2);ok&=abs((int)l->at-w)<=1&&l->at<5;k|=1<<l->at;n1+=l->at==w;}yes("WALK drunk: a neighbour or the same, and everywhere in time",ok&&k==31&&n1>200&&n1<700);}
  /* the knobs: SELECT through the kinds and back, MODE */
  {cell_t was;ui_boot();ui_map(0);cur=2*16+6;M.c[cur].vel=33;was=M.c[cur];for(k=0;k<T_COUNT-1;k++)ui_enc(K_SELECT,1);was.at=M.c[cur].at;was.dir=M.c[cur].dir;yes("SELECT round all the kinds: as it was",!memcmp(&was,&M.c[cur],sizeof was));
   cur=2*16;ui_enc(K_3,2);yes("MODE to TURING",M.c[cur].type==T_FOUNT&&fount_(&M.c[cur])==F_TURING&&M.c[cur].vel==11);ui_enc(K_4,-9);yes("  CHNG to 0",M.c[cur].vel==1);ui_draw();for(k=0;k<60;k++)ui_draw();ui_enc(K_SELECT,2);for(k=0,ok=1;k<8;k++)ok&=M.c[cur].note[k]<36;yes("  made a lantern: its notes are notes",M.c[cur].type==T_BELL&&ok&&M.c[cur].vel>9&&M.c[cur].net==1);}
  sv_boot();
}
/* the FM-1's own sounds: PAD, a court's chord, the reverb, ENV and AIR */
static float loud(int blocks){static float L[512],R[512];float e=0;int i;while(blocks--){syn_run(L,R,512,20000,0,(float)M.verb*.01f,(float)map_tail(&M)*.01f);for(i=0;i<512;i++)e+=L[i]*L[i]+R[i]*R[i];}return e;}
static int nh,hm[16];static void heard(int c,int t,int m,int v){(void)c;(void)t;(void)v;if(nh<16)hm[nh++]=m;}
void syn_play(int,int,int,int,int,uint32_t);
static void sounds(void)
{
  int i,k;float a,b;cell_t*c;map_t m;
  ui_boot();ui_map(0);out_off_all();loud(400);
  syn_play(SND_PAD,40,T_COURT,60,100,2000);a=loud(4);loud(80);b=loud(4);yes("PAD swells",b>a*4);loud(60);a=loud(4);yes("  and holds",a>b*.6f);loud(400);yes("  then ends: silence",loud(4)<1e-6f);
  for(i=0;i<20;i++)syn_play(SND_PAD,i,T_COURT,40+i,127,20000);{static float L[512],R[512];float pk=0;for(k=0;k<300;k++){syn_run(L,R,512,20000,.9f,1.f,1.f);for(i=0;i<512;i++){float q=fabsf(L[i])>fabsf(R[i])?fabsf(L[i]):fabsf(R[i]);if(!(q<pk))pk=q;}}yes("20 long pads, echo and reverb full: never past 1",pk<=1.01f);}
  out_off_all();loud(400);M.verb=0;for(k=0;k<3000&&loud(4)>0;k++);yes("  STOP, and it all dies away",loud(4)<1e-9f);
  M.verb=60;M.tail=101;syn_note(40,T_BELL,60,100);loud(300);a=loud(40);M.verb=0;out_off_all();for(k=0;k<3000&&loud(4)>0;k++);syn_note(40,T_BELL,60,100);loud(300);b=loud(40);M.tail=0;yes("the reverb rings on",a>b*4+1e-5f);
  {static const char*const NM[]={"FM","PAD","BASS","PLUCK","FLUTE","BELL","DRUM"};int s;
   M.verb=0;for(s=0;s<SND_COUNT;s++){char w[60];out_off_all();loud(700);syn_play(s,40,T_COURT,62,100,400);a=loud(30);loud(1400);b=loud(4);sprintf(w,"  %s: heard, and ends by itself",NM[s]);yes(w,a>.5f&&b<1e-6f);}
   for(s=0;s<SND_COUNT;s++)for(i=0;i<20;i++)syn_play(s,i,T_COURT,36+4*i,127,20000);{static float L[512],R[512];float pk=0;int fine=1;for(k=0;k<300;k++){if(k%10==0)for(s=0;s<SND_COUNT;s++)syn_play(s,k%128,T_COURT,36+k%72,127,3000);syn_run(L,R,512,20000,.9f,1.f,1.f);for(i=0;i<512;i++){if(!(fabsf(L[i])<=1.01f&&fabsf(R[i])<=1.01f))fine=0;pk=fmaxf(pk,fabsf(L[i]));}}yes("all seven at once, over and over: never past 1",fine&&pk>.3f);}
   out_off_all();for(k=0;k<3000&&loud(4)>0;k++);yes("  STOP, and all of it dies away",loud(4)<1e-9f);
   syn_play(SND_BASS,1,T_COURT,67,100,5000);syn_play(SND_BASS,1,T_COURT,60,100,5000);syn_play(SND_BASS,1,T_COURT,64,100,5000);loud(20);a=0;{static float L[512],R[512];float was=0;int z=0;for(k=0;k<86;k++){syn_run(L,R,512,20000,0,0,0);for(i=0;i<512;i++){z+=was<=0&&L[i]>0;was=L[i];}}yes("BASS of a chord: its lowest note, one",z>=64&&z<=67);}out_off_all();loud(400);}
  map_clear();put(5,2,T_FOUNT,E_)->rate=16;cur=2*16+6;c=&M.c[cur];cell_init(c,T_COURT);c->ports=15;c->size=4;c->walk=W_ALL;c->note[0]=0;c->note[1]=2;c->note[2]=4;c->note[3]=2;nh=0;eng_rewind();for(i=0;i<4;i++)eng_step(heard);
  yes("WALK ALL: a chord, each pitch once",nh==3&&hm[0]!=hm[1]&&hm[1]!=hm[2]);c->out=O_CROW;nh=0;eng_rewind();for(i=0;i<4;i++)eng_step(heard);yes("  on crow, its first note",nh==1);c->out=O_FM1;
  c->och=0;c->len=2;ui_btn(B_ENV,1);ui_enc(K_2,1);yes("ENV: PAD, held for 8",c->och==SND_PAD&&c->len==8);ui_draw();ui_enc(K_1,1);yes("  OUT to MIDI: channel 1",c->out==O_MIDI&&c->och==1);ui_enc(K_1,-1);yes("  and back: FM",c->och==SND_FM);ui_enc(K_2,1);ui_enc(K_2,1);yes("  past PAD, its short LEN again",c->och==SND_BASS&&c->len==8);ui_enc(K_2,-1);ui_btn(B_ENV,1);
  for(i=0;i<3;i++)ui_btn(B_GLO,1);ui_enc(K_1,8);ui_enc(K_2,-4);ui_draw();yes("AIR: the reverb and its tail",M.verb==40&&map_tail(&M)==30);for(i=0;i<3;i++)ui_btn(B_GLO,1);
  m=M;sv_put(8,&M,1);ui_map(1);yes("  another map has none",!M.verb&&!M.tail);yes("  saved and back",sv_get(8,&m)&&m.verb==40&&map_tail(&m)==30&&m.c[2*16+6].och==SND_PAD&&m.c[2*16+6].walk==W_ALL);ui_map(0);out_off_all();
}
/* SWING: where the notes, their ends and the clock's pulses fall, in frames (a block is 32, and each may be up to one early) */
static long sg_t; static struct { long t; uint32_t st; } sg_e[4000]; static int sg_n_;
static void sg_play(long frames) { long to = sg_t + frames; while (sg_t < to) { run_block(32); sg_t += 32; } }
static int sg_near(long a, float b) { return a > b - 70 && a < b + 40; }
static void sg_put(uint32_t p) { const uint32_t s = p >> 8 & 255u; if (sg_n_ < 4000) { sg_e[sg_n_].t = sg_t; sg_e[sg_n_++].st = s >= 0xF0u ? s : p >> 24 && (s & 0xF0u) == 0x90u ? 0x90u : 0x80u; } }
/* the k-th note on, off or pulse is where the swing has it */
static int sg_fine(int sw, float s, int len)
{
    int i, on = 0, off = 0, pl = 0, good = 1; const float h = (float)sw * .02f;
    for (i = 0; i < sg_n_; i++) {
        if (sg_e[i].st == 0x90) { good &= sg_near(sg_e[i].t, s * ((float)on + (on & 1 ? h : 0))); on++; }
        else if (sg_e[i].st == 0x80) { const int e = off + len; const float d = (float)sg_e[i].t - s * ((float)e + (e & 1 ? h : 0)); good &= d < 40 && d > s * -.12f; off++; }
        else if (sg_e[i].st == 0xF8) { good &= sg_near(sg_e[i].t, s * (float)pl / 6.f); pl++; }
    }
    return good && on > 60 && off > 58 && pl > 380;
}
static void swing_test(void)
{
    static const uint8_t SW[5] = {0, 1, 8, 16, 25}; int i, k, good, a, b; float per;
    ms(1200);
    for (k = 0, good = 1; k < 5; k++) { { cell_t *c; map_clear(); crow_here = 0; M.cin = 0; M.bpm = 60; put(0, 0, 1, E_)->rate = 1; c = put(1, 0, 3, W_); c->note[0] = c->note[1] = 5; c->out = O_MIDI; c->och = 1; c->len = 1; c->vel = 127; run_block(32); } M.mclk = 1; M.bpm = (uint8_t)(60 + 30 * k); M.swing = SW[k]; run_block(32); sg_n_ = 0; sg_t = 0; sg_on_ = 1; run_cmd(C_PLAY); per = 44100.f * 15.f / (float)M.bpm; sg_play((long)(per * 65.f)); sg_on_ = 0;
        good &= sg_fine(SW[k], per, 1); run_cmd(C_PLAY); run_block(32); }
    yes("SWING: every other 16th late by as much as it says, the clock out even", good);
    /* a clock in: the same, by its pulses; Stop between a pulse and its late note, Continue: none lost */
    { cell_t *c; map_clear(); crow_here = 0; M.cin = 0; M.bpm = 60; put(0, 0, 1, E_)->rate = 1; c = put(1, 0, 3, W_); c->note[0] = c->note[1] = 5; c->out = O_MIDI; c->och = 1; c->len = 1; c->vel = 127; run_block(32); } M.swing = 25; sg_n_ = 0; sg_t = 0; sg_on_ = 1; run_start_in(1); for (i = 0; i < 6 * 32; i++) { run_pulse_in((uint32_t)(5000 + i * 21)); sg_play(926); if (i == 6 * 9) { run_stop_in(); sg_play(4000); run_start_in(0); } }
    for (i = a = b = 0; i < sg_n_; i++) if (sg_e[i].st == 0x90) a++; yes("  a MIDI clock in: 32 notes in 32 16ths, one Stop and Continue among them", a >= 32 && a <= 33);
    { long w0 = 0, w1 = 0, was = -1; int c = 0; for (i = 0; i < sg_n_; i++) if (sg_e[i].st == 0x90) { if (c > 13) { if (c & 1) w0 += sg_e[i].t - was; else w1 += sg_e[i].t - was; } was = sg_e[i].t; c++; } yes("  long, short, long, short", (float)w0 > (float)w1 * 2.5f && (float)w0 < (float)w1 * 3.6f); }
    run_stop_in(); sg_on_ = 0; run_block(32); ms(700);
    /* from the top again while one waits: it does not sound late over the start */
    { cell_t *c; map_clear(); crow_here = 0; M.cin = 0; M.bpm = 60; put(0, 0, 1, E_)->rate = 1; c = put(1, 0, 3, W_); c->note[0] = c->note[1] = 5; c->out = O_MIDI; c->och = 1; c->len = 1; c->vel = 127; run_block(32); } M.swing = 25; run_cmd(C_PLAY); ms(300); run_crow_reset(); sg_n_ = 0; sg_t = 0; sg_on_ = 1; sg_play(11025); for (i = a = 0; i < sg_n_; i++) a += sg_e[i].st == 0x90; yes("  back to the top: one note in the first 16th", a == 1); run_cmd(C_PLAY); run_block(32); sg_on_ = 0;
    /* what the picture is moved by: on through each step, never back but at a new one */
    { cell_t *c; map_clear(); crow_here = 0; M.cin = 0; M.bpm = 60; put(0, 0, 1, E_)->rate = 1; c = put(1, 0, 3, W_); c->note[0] = c->note[1] = 5; c->out = O_MIDI; c->och = 1; c->len = 1; c->vel = 127; run_block(32); } M.swing = 20; run_cmd(C_PLAY); run_block(32); { int was = run_phase(), n = 0; for (i = 0, good = 1; i < 11025 * 8 / 32; i++) { run_block(32); k = run_phase(); if (k < was - 2) { n++; good &= was > 240 && k < 12; } was = k; } yes("  the step's place runs evenly from one note to the next", good && n >= 7 && n <= 8); } run_cmd(C_PLAY); run_block(32); M.swing = 0; M.mclk = 0;
}
/* a save made before there was a tide or cargo, by the firmware of then: read, played and kept as it was */
#include "old_save.h"
static uint32_t oh_;static void old_ev(int c,int t_,int m,int v){oh_=(oh_^(uint32_t)(c|t_<<8|m<<16|v<<24))*16777619u;}
static void old_test(void)
{
  int i,k,ok=1,plays=1;map_t m;uint8_t was[SV_LEN];
  memset(chip_,255,SV_LEN);memcpy(chip_,OLD_SAVE,sizeof OLD_SAVE);memcpy(was,chip_,SV_LEN);sv_boot();
  for(k=1;k<=4;k++){ok&=sv_get(k,&m)&&m.tide==TD_OFF&&!m.deep;M=m;oh_=2166136261u;eng_rewind();for(i=0;i<600;i++)eng_step(old_ev);plays&=oh_==OLD_PLAYS[k-1];}
  yes("a save from before: its four maps, with no tide",ok);yes("  each plays note for note what it did",plays);
  for(k=1;k<=4;k++){sv_get(k,&m);sv_put(k,&m,0);}sv_get(4,&m);sv_put(4,&m,0);sv_write();yes("  saved again: the same bytes in every place",!memcmp(chip_+14,was+14,SV_LEN-14));
  memset(chip_,255,SV_LEN);sv_boot();
}
/* TIDE: the sea over the edges of the map, by the bar */
static void tide_test(void)
{
  int i,k,n,ok,t16[3],a,b;cell_t*f,*w;map_t g;static char dry[600],wet[600];
  map_clear();for(i=0,ok=1;i<600;i++)ok&=!eng_tide(i);yes("TIDE off: no water",ok&&!M.tide&&map_deep(&M)==2);
  for(M.tide=TD_16,ok=1;M.tide<=TD_32;M.tide++)for(M.deep=1;M.deep<=3;M.deep++){const int len=M.tide==TD_16?256:512;
   for(i=n=0;i<len;i++){k=eng_tide(i);ok&=k==eng_tide(len-1-i)&&k==eng_tide(i+len)&&k<=M.deep;if(i)ok&=abs(k-eng_tide(i-1))<=1&&(k==eng_tide(i-1)||i%16==0);n|=1<<k;}
   ok&=!eng_tide(0)&&eng_tide(len/2)==M.deep&&!eng_tide(len-1)&&n==(2<<M.deep)-1;}
  yes("  low at PLAY, high half way, low at the end, a square at a time, on the bar; and again",ok);
  M.tide=TD_16;M.deep=3;for(k=0;k<3;k++)for(t16[k]=0;eng_tide(t16[k])<=k;t16[k]+=16);yes("  16 bars, DEEP 3: a square every two bars",t16[0]==32&&t16[1]==64&&t16[2]==96);
  for(i=n=0;i<128;i++)n+=from_edge(i)>=3;yes("  DEEP 3 leaves two rows dry",n==20&&from_edge(3*16+3)==3&&from_edge(4*16+12)==3&&from_edge(2*16+8)==2);
  /* a fountain in the middle, a lantern in the row at the edge: the signal is lost in the water */
  map_clear();f=put(4,3,T_FOUNT,N_);f->rate=1;put(4,0,T_BELL,S_);strcpy(dry,(beats(4,256),beat_));M.tide=TD_16;M.deep=1;strcpy(wet,(beats(4,256),beat_));
  for(i=0,ok=1;i<256;i++)ok&=wet[i]==(i<64||i>=192?dry[i]:'.')||(i>=192&&i<195);yes("  a lantern under water: silent, and back as the sea goes out",ok&&dry[70]=='x'&&wet[70]=='.'&&wet[200]=='x');
  strcpy(wet,(beats(4,256),beat_));beats(4,256);yes("  the same each time",!strcmp(wet,beat_));
  /* what stands there as the water comes is gone, as at the edge */
  eng_rewind();for(i=0;i<64;i++)eng_step(tap2);a=nsig;eng_step(tap2);for(i=k=0;i<(int)nsig;i++)k+=from_edge(sig[i].y*16+sig[i].x)<1;yes("  no signal is in the water",a>0&&!k&&eng_sea()==1);
  /* a fountain under it: nothing leaves, TURING's loop stays, a DOOR waits */
  map_clear();M.tide=TD_16;M.deep=1;f=put(0,3,T_FOUNT,E_);f->rate=1;put(2,3,T_BELL,W_);beats(3*16+2,256);for(i=n=0;i<256;i++)n+=beat_[i]=='x';for(i=66,ok=1;i<192;i++)ok&=beat_[i]=='.';yes("  a fountain under water sends nothing",ok&&n>100&&beat_[60]=='x'&&beat_[200]=='x');
  fount_mode(f,F_DOOR);eng_rewind();for(i=0;i<70;i++)eng_step(tap2);eng_knock(3*16);bs2=3*16+2;for(nb_=0,memset(beat_,0,200);nb_<130;nb_++){beat_[nb_]='.';eng_step(tap);}yes("  a DOOR opened there goes when it is dry",f->at==0&&strchr(beat_,'x')==beat_+192-70+1);
  /* bridges, wells */
  map_clear();f=put(4,3,T_FOUNT,E_);f->rate=1;put(6,3,T_TUNNEL,W_);put(4,0,T_TUNNEL,E_);put(6,0,T_BELL,W_);put(8,4,T_TUNNEL,E_);put(10,4,T_BELL,W_);M.tide=TD_16;M.deep=1;beats(6,130);a=beat_[100]=='x';b=beat_[60]=='x';beats(4*16+10,130);yes("  a bridge there lets nothing out; another on its net does",!a&&b&&beat_[100]=='x');
  map_clear();f=put(4,0,T_FOUNT,E_);f->rate=1;w=put(5,0,T_WELL,15);w->rate=2;w->late=1;M.tide=TD_16;M.deep=1;eng_rewind();for(i=0;i<65;i++)eng_step(tap2);a=w->at;b=w->dir;for(;i<190;i++)eng_step(tap2);yes("  a well keeps what it holds",w->at==a&&w->dir==b&&nsig==0);
  /* the cells the map leaves out of a save: with a tide two bytes more, without one none */
  map_clear();put(3,3,T_FOUNT,E_);memset(chip_,255,SV_LEN);sv_boot();sv_put(1,&M,1);n=chip_[16];(void)n;sv_write();n=chip_[16];M.tide=TD_32;M.deep=3;sv_put(1,&M,1);sv_write();yes("  saved with the map, in two bytes more",chip_[16]==n+2&&sv_get(1,&g)&&g.tide==TD_32&&g.deep==3);
  M.tide=9;M.deep=77;g=M;ui_take(&g);yes("  a value there isn't: off, and the usual depth",M.tide==TD_OFF&&map_deep(&M)==DEEP_0);
  yes("  the editor's message is no longer than before",(sizeof(map_t)+55)/56==49&&__builtin_offsetof(map_t,tide)==13+128*sizeof(cell_t));
  /* on the screen: a square of water where there was a dot */
  ui_map(1);for(k=0;k<1600;k++)ui_draw();gen=0;cur=3*16+7;ui_draw();a=0;for(i=0;i<120;i++)a+=fb[(52+1)*120+i]!=0;M.tide=TD_16;gen=130;ui_draw();for(i=b=0;i<120;i++)b+=fb[(52+1)*120+i]!=0;yes("  it is on the map",b>a+30);
  map_clear();memset(chip_,255,SV_LEN);ui_boot();for(k=0;k<1600;k++)ui_draw();run_block(32);
}
/* CARGO: a court loads a signal with the note it played, a lantern that takes cargo plays it and empties it */
static int cg_[16],cn_;static void cg(int c,int t_,int m,int v){(void)t_;(void)v;if(c==bs2&&cn_<16)cg_[cn_++]=m;}
static int cargo_is(int c,int n,const int*deg){int i,ok=1;bs2=c;cn_=0;eng_rewind();for(i=0;i<n;i++)eng_step(cg);for(n=0;deg[n]>=0;n++);for(i=0;i<cn_;i++)ok&=cg_[i]==note_midi(deg[i%n]);return ok&&cn_>=n;}   /* (every note heard, round and round) */
static cell_t*cargo_row(void)                                  /* a fountain every 8, a court of three, a lantern that takes cargo */
{cell_t*c;map_clear();put(0,3,T_FOUNT,E_);c=put(2,3,T_COURT,15);c->size=3;c->note[0]=20;c->note[1]=7;c->note[2]=12;c=put(5,3,T_BELL,W_|E_);c->note[0]=3;cell_cargo_to(c,1);return c;}
static void cargo_test(void)
{
  int i,k,ok;cell_t*l,*c;map_t g;static const int THREE[]={20,7,12,-1},OWN[]={3,3,3,3,-1},LAST[]={9,9,9,9,-1};
  l=cargo_row();yes("CARGO: the court's notes, one by one, at the lantern",cargo_is(3*16+5,38,THREE));cell_cargo_to(l,0);yes("  off: its own",cargo_is(3*16+5,38,OWN)&&l->net==1);
  yes("  a signal is no bigger for it",sizeof(sig_t)==4);
  cell_cargo_to(l,1);c=put(8,3,T_BELL,W_);c->note[0]=9;cell_cargo_to(c,1);yes("  the lantern after it: nothing left, its own",cargo_is(3*16+8,41,LAST));
  cell_cargo_to(l,0);yes("  past a lantern that takes none, it is still there",cargo_is(3*16+8,41,THREE));cell_cargo_to(l,1);
  l=cargo_row();M.c[3*16+2].ports=0;yes("  nothing carried: its own",(M.c[3*16+2].type=T_NONE,cargo_is(3*16+5,38,OWN)));
  /* a later court's instead; a gate, a bridge and a gate hit on its shut side pass it on */
  l=cargo_row();c=put(3,3,T_COURT,15);c->size=1;c->note[0]=9;yes("  a later court's note instead",cargo_is(3*16+5,38,LAST));
  l=cargo_row();put(3,3,T_GATE,W_|E_);yes("  through a gate",cargo_is(3*16+5,38,THREE));M.c[3*16+3].ports=N_|S_;yes("  and one it turns over",cargo_is(3*16+5,38,THREE));
  l=cargo_row();put(3,3,T_TUNNEL,W_);put(4,3,T_TUNNEL,E_);yes("  over a bridge",cargo_is(3*16+5,38,THREE));
  /* a well: what the one that filled it carried, for all it pours */
  l=cargo_row();c=put(3,3,T_WELL,W_|E_);c->rate=3;c->late=2;{static const int P[]={12,12,12,12,12,12,-1};yes("  a well pours what the last one in carried",cargo_is(3*16+5,50,P)&&cn_==6);}
  /* a chord: its first note; the key may change on the way, the note stays in it */
  l=cargo_row();M.c[3*16+2].walk=W_ALL;{static const int F[]={20,20,20,-1};yes("  a chord: its first",cargo_is(3*16+5,30,F));}
  l=cargo_row();bs2=3*16+5;cn_=0;eng_rewind();for(i=0;i<4;i++)eng_step(cg);M.root=7;for(;i<8;i++)eng_step(cg);yes("  the key changed on its way: the note goes with it",cn_==1&&cg_[0]==note_midi(20));
  /* its device and its output stay; saved; other kinds have none */
  l=cargo_row();l->out=O_MIDI;l->och=5;cell_dev_to(l,3);yes("  its device beside it",cell_dev(l)==3&&cell_cargo(l));sv_boot();sv_put(1,&M,1);yes("  saved with the map",sv_get(1,&g)&&cell_cargo(&g.c[3*16+5])&&cell_dev(&g.c[3*16+5])==3&&g.c[3*16+5].och==5);
  g=M;ui_take(&g);yes("  and from the editor",cell_cargo(&M.c[3*16+5])&&cell_dev(&M.c[3*16+5])==3);l=&M.c[3*16+5];l->net=200;g=M;ui_take(&g);yes("    whatever it sends",cell_dev(l)<=4);
  for(k=1,ok=1;k<T_COUNT;k++){if(k==T_BELL)continue;l=cargo_row();cell_turn(l,k);ok&=l->net==1&&!cell_cargo(l);cell_turn(l,T_BELL);ok&=!cell_cargo(l);}yes("  made another kind and back: off",ok);
  /* the panel: ENV, ENV on a lantern */
  ui_boot();for(k=0;k<1600;k++)ui_draw();ui_map(0);l=&M.c[2*16+3];cur=2*16+3;ui_btn(B_ENV,1);ui_btn(B_ENV,1);ui_draw();ui_enc(K_2,3);ui_enc(K_4,-3);ok=!cell_cargo(l)&&l->vel==95;ui_enc(K_1,1);ui_draw();yes("ENV, ENV on a lantern: CARGO",ok&&cell_cargo(l)&&ui_test_page()==1);
  ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  FX takes it back",!cell_cargo(l));ui_enc(K_1,1);ui_enc(K_1,-1);yes("  and off again",!cell_cargo(l)&&l->net==1);ui_enc(K_1,1);ui_btn(B_ENV,1);yes("  ENV: back",ui_test_page()==0);
  ui_btn(B_ENV,1);ui_enc(K_1,1);yes("  OUT turned: the cargo stays",cell_cargo(l)&&l->out==O_MIDI&&cell_dev(l)==0);ui_btn(B_ENV,1);ui_btn(B_ENV,1);
  cur=2*16+6;ui_btn(B_ENV,1);ui_btn(B_ENV,1);yes("  a court has none: ENV, ENV is back",ui_test_page()==0);
  map_clear();memset(chip_,255,SV_LEN);cur=0;ui_boot();for(k=0;k<1600;k++)ui_draw();run_block(32);
}
/* the whole save, out and back over SysEx (link.c 04 to 06) */
static uint8_t file_[69][72];static int file_n;
static int sx_find(int cmd,int nth){int i,k=0;for(i=0;i+5<sxn;i++)if(sx[i]==0xF0&&sx[i+4]==cmd&&k++==nth)return i;return -1;}
static void ask_(int cmd,int a){uint8_t q[7]={0xF0,0x7D,'I','N',(uint8_t)cmd,(uint8_t)a,0xF7};sxn=0;if(a<0){q[5]=0xF7;tell(q,6);}else tell(q,7);}
static int put_back(int over){int i;for(i=0;i<file_n;i++){sxn=0;tell(file_[i],72);if(sx[4]!=0x16||sx[6]!=i)return -1;}ask_(6,over?1:-1);return sx[4]==0x17?sx[5]:-1;}
static void whole_test(void)
{
  int i,k,ok;static uint8_t was[SV_LEN];map_t g;
  for(k=0;k<4;k++)run_block(32);memset(chip_,255,SV_LEN);ui_boot();for(k=0;k<1600;k++)ui_draw();ask_(4,-1);yes("the whole save: an empty FM-1 has none",sx[4]==0x14&&!sx[6]&&!sx[7]&&sxn==9);
  for(k=1;k<=5;k++){map_clear();M.bpm=60+k;for(i=0;i<20;i++)any(&M.c[rand()%128],1+rand()%(T_COUNT-1));M.tide=k%3;M.deep=k%4;sv_put(k,&M,1);}ch_rows[0]=0x21;ch_rows[1]=0x32;Own.glide=7;held();ui_btn(B_SAVE,1);ui_btn(B_SAVE,0);for(k=0;k<90;k++)ui_draw();memcpy(was,chip_,SV_LEN);
  ask_(4,-1);ok=sx[4]==0x14&&sx[6]==69;for(i=0,file_n=0;i<69;i++){k=sx_find(0x15,i);if(k<0||sx[k+6]!=i){ok=0;break;}memcpy(file_[file_n],sx+k,72);file_[file_n++][4]=5;}yes("  read, in 69 messages",ok&&file_n==69);
  memset(chip_,255,SV_LEN);ui_boot();Own.glide=0;yes("  put back in an empty FM-1, byte for byte",put_back(0)==0&&!memcmp(chip_,was,SV_LEN));
  for(k=1,ok=1;k<=5;k++)ok&=sv_get(k,&g)&&g.bpm==60+k&&g.tide==k%3;yes("    its maps, chain and settings there at once",ok&&Own.glide==7&&ch_rows[0]==0x21&&ch_rows[1]==0x32);
  file_[3][20]^=1;wr=0;yes("  a damaged one: refused, nothing written",put_back(0)==1&&!wr);file_[3][20]^=1;file_n=68;yes("  not all of it: refused",put_back(0)==1&&!wr);file_n=69;
  run_cmd(C_PLAY);run_block(32);yes("  while it plays: refused",put_back(0)==5&&!wr);run_cmd(C_PLAY);run_block(32);ask_(6,-1);yes("    stopped, asked again: taken",sx[4]==0x17&&!sx[5]);
  memset(chip_,0,SV_LEN);memcpy(chip_,"CAR1",4);chip_[99]=9;ui_boot();wr=0;ask_(4,-1);yes("  another firmware's save there: it says so",sx[4]==0x14&&!sx[6]&&sx[7]==1);yes("    and asks before it writes over it",put_back(0)==4&&!wr);ask_(6,1);yes("    with a yes, written",!sx[5]&&!memcmp(chip_,was,SV_LEN));
  /* the editor's beside it: neither takes the other's chunks */
  sxn=0;tell(file_[0],72);ask_(3,-1);yes("  its parts are never a map",sx[4]==0x13&&sx[5]==1);ask_(1,-1);yes("  and the editor's GET works after it",sx[4]==0x10&&sx[5]==49&&sx_find(0x11,48)>=0&&sx_find(0x11,49)<0);ask_(6,-1);yes("    its parts never a save",sx[5]==1);
  {static uint8_t q[80];int c;for(c=0;c<100;c++){for(i=0;i<20000;i++){}q[0]=0xF0;q[1]=0x7D;q[2]='I';q[3]='N';q[4]=(uint8_t)(4+rand()%3);for(i=5;i<71;i++)q[i]=rand()&127;q[71]=0xF7;sxn=0;tell(q,72);}yes("  noise writes nothing",!memcmp(chip_,was,SV_LEN));}
  own_boot();memset(chip_,255,SV_LEN);ch_rows[0]=ch_rows[1]=0;map_clear();cur=0;ui_boot();for(k=0;k<1600;k++)ui_draw();crow_here=0;ms(60);crow();
}
/* DOOR: a fountain that waits. Opened by a key on SHORE, a MIDI note, crow, or HEAR; it goes on the next of its RATE steps */
extern uint8_t led_key[];static void doors_(void)
{
  int i,k,n,ok;cell_t*f,*g;map_t m;map_clear();ui_boot();for(i=0;i<80;i++)ui_draw();map_clear();if(playing){run_cmd(C_PLAY);run_block(32);}crow_here=0;M.cin=0;Own.in2=0;
  f=put(1,2,T_FOUNT,E_);put(2,2,T_BELL,W_);fount_mode(f,F_DOOR);yes("DOOR: at once, for anything",f->rate==1&&f->vel==DK_ANY);yes("  shut, it waits",!strchr(beats(2*16+2,40),'x'));
  eng_knock(33);yes("  opened: one signal, once",!strcmp(beats(2*16+2,8),"x......."));
  f->rate=8;f->late=2;eng_rewind();bs2=34;memset(beat_,0,sizeof beat_);memset(beat_,'.',24);for(nb_=0;nb_<24;nb_++){if(nb_==4||nb_==5)eng_open(DK_C+3);eng_step(tap);}yes("  RATE 8, LATE 2: on the next one, twice opened or not",!strcmp(beat_,"..........x............."));
  f->vel=DK_C+3;eng_open(DK_C+4);eng_open(DK_IN1);ok=!f->at;eng_open(DK_C+3);yes("  its own note, and no other",ok&&f->at);f->at=0;f->rate=1;f->late=0;
  sv_put(1,&M,1);yes("  saved with the map",sv_get(1,&m)&&fount_(&m.c[33])==F_DOOR&&m.c[33].vel==DK_C+3&&m.c[33].rate==1);fount_mode(f,F_SPIN);yes("  another mode: every 8 again",f->rate==8);fount_mode(f,F_DOOR);
  /* the panel: the mode, the key, HEAR while it is stopped */
  cur=33;ui_btn(B_OCTU,0);fount_mode(f,F_SPIN);ui_enc(K_3,1);yes("KNOB 3 to DOOR",fount_(f)==F_DOOR);for(k=0,ok=1;k<20;k++){ok&=f->vel>=DK_ANY&&f->vel<=DK_IN2;ui_enc(K_4,1);ui_draw();}yes("  KNOB 4: ANY to IN2",ok&&f->vel==DK_IN2);ui_enc(K_4,-30);yes("  and back",f->vel==DK_ANY);
  ui_key(25,1);run_block(32);yes("  HEAR, stopped: it goes on PLAY",f->at&&!playing);ui_draw();run_cmd(C_PLAY);run_block(32);yes("  and it has",!f->at&&playing&&nsig==0&&gen==1);
  /* SHORE's keys, two doors: any, and D (key 9 is D) */
  g=put(5,5,T_FOUNT,E_);fount_mode(g,F_DOOR);g->vel=DK_C+2;f->vel=DK_C+9;f->rate=g->rate=64;run_cmd(C_PLAY);run_block(32);for(k=0;k<9&&!(led_key[0]==0&&led_key[9]==2);k++){ui_btn(B_GLO,1);ui_draw();}
  for(i=0,ok=1;i<27;i++)ok&=led_key[i]==((i+5)%12==2||(i+5)%12==9?2:0);yes("SHORE: the keys that open one are lit",ok);n=cur;ui_key(3,1);ui_draw();run_block(32);yes("  another does nothing, and stays there",!playing&&cur==n&&led_key[9]==2);
  ui_key(9,1);ui_key(9,1);run_block(32);yes("  stopped, a key starts it, and its door goes",playing&&!g->at&&nsig==1&&!f->at);ui_key(21,1);run_block(32);yes("  the octave above opens it too, and waits",g->at&&!f->at);g->at=0;
  run_heard(0x9A,69,90);yes("a MIDI note: the A door",f->at&&!g->at);f->at=0;run_heard(0x80,69,90);run_heard(0x90,69,0);yes("  letting go opens nothing",!f->at);
  f->vel=DK_IN2;g->vel=DK_ANY;crow_here=1;M.cin=IN_CLOCK;Own.in2=IN_DOOR;ms(5);crow();yes("crow: IN 2 sends pulses",strstr(log_,"input[2].mode('change',1,0.1,'rising')")!=0);crow_in_((const uint8_t*)"^^change(1,1)\n",14);run_block(32);ok=!f->at;crow_in_((const uint8_t*)"^^change(2,1)\n",14);run_block(32);yes("  one at IN 2 opens its doors, and ANY's",ok&&f->at&&g->at);
  M.cin=0;run_cmd(C_PLAY);run_block(32);f->at=g->at=0;run_heard(0x90,69,90);crow_in_((const uint8_t*)"^^change(2,1)\n",14);run_block(32);yes("  stopped: none waits",!g->at&&!f->at);
  ui_btn(B_HOME,1);for(k=0;k<15;k++)ui_draw();ui_btn(B_HOME,0);ui_btn(B_SAVE,1);ui_btn(B_SAVE,0);for(k=0;k<120;k++)ui_draw();Own.in2=0;ui_boot();yes("  the input on DOOR is kept",Own.in2==IN_DOOR);
  Own.in2=0;M.cin=0;crow_here=0;map_clear();cur=0;ui_btn(B_HOME,1);ui_btn(B_HOME,0);ui_key(0,1);for(k=0;k<80;k++)ui_draw();if(playing){run_cmd(C_PLAY);run_block(32);}memset(chip_,255,SV_LEN);ui_boot();
}

/* CHAIN: the saved maps in an order. Map n: a fountain every step into a lantern at column n, on MIDI channel n */
extern uint8_t ui_moved;extern uint8_t ui_test_from(void),ui_test_page(void),ui_test_chain(void);int ui_carrying(void);
#define from_() ui_test_from()
#define page_() ui_test_page()
#define ch_on_() ui_test_chain()
#define ui_carrying_() ui_carrying()
void ui_sync(void);int ui_take(const map_t*);
static void cm(int n,int out){cell_t*c;map_clear();M.bpm=60+30*n;M.root=n;put(0,0,T_FOUNT,E_)->rate=1;c=put(n,0,T_BELL,W_);c->note[0]=c->note[1]=5;c->out=out;c->och=out==O_MIDI?n:0;c->len=1;c->vel=100;}
static int mapn(void){return M.root;}                          /* which one plays */
static void look(int n){while(n--){run_block(32);if(n%16==0)ui_draw();}}
static void steps(int n){const uint32_t to=ch_n+n;int g=0;while(ch_n<to&&playing&&g++<4000000){run_block(32);if(g%16==0)ui_draw();}}
static void row_(int at,int place,int bars){ch_rows[at]=place|bars<<4;}
static void to_chain(void){int k;for(k=0;k<9&&ui_test_page()!=6;k++)ui_btn(B_GLO,1);}
static int nowp(void){run_cmd(C_PLAY);look(64);return playing;}
static void chain_begin(void){int n;if(playing)nowp();memset(chip_,255,SV_LEN);ui_boot();look(1600);for(n=1;n<=4;n++){cm(n,O_MIDI);sv_put(n,&M,1);}sv_write();ui_boot();look(1600);M.mclk=0;crow_here=0;}
static void chains(void)
{
 int i,k,n,ok;map_t m,g;char seq[200];
 chain_begin();yes("CHAIN: off at first, no rows",!ch_rows[0]&&ch_row==CH_HELD);
 to_chain();ui_draw();ui_key(0,1);ui_key(2,1);ui_key(4,1);yes("  three white keys: maps 1, 2, 3, 16 bars each",ch_rows[0]==(1|4<<4)&&ch_rows[1]==(2|4<<4)&&ch_rows[2]==(3|4<<4)&&!ch_rows[3]);
 ui_key(26,1);ui_key(1,1);yes("  the other keys do nothing",!ch_rows[3]&&M.c[0].type);
 ui_enc(K_1,-9);ui_enc(K_3,-9);yes("  KNOB 3: one bar",ch_bars(0)==1);ui_enc(K_3,9);yes("    to 64",ch_bars(0)==64);ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  FX: the row before that knob",ch_bars(0)==16);ui_btn(B_FX,1);for(k=0;k<15;k++)ui_draw();ui_btn(B_FX,0);yes("    held: back again",ch_bars(0)==64);
 row_(0,1,0);row_(1,2,1);row_(2,3,0);ui_enc(K_4,1);
 /* LOOP, each step of it: which map, no step lost */
 nowp();yes("PLAY: from the first row",ch_row==0&&mapn()==1);for(i=0,seq[0]=0;i<20;i++){n=ch_row;sprintf(seq+strlen(seq),"%d:%d ",mapn(),(int)ch_bars(n));k=0;for(int z_=0;z_<400000&&(ch_row==n&&k++<900000);z_++)look(1);}
 yes("LOOP: 1 a bar, 2 two, 3 one, round and round",!strncmp(seq,"1:1 2:2 3:1 1:1 2:2 3:1 1:1 ",28));
 nowp();log_[0]=0;sg_n_=0;sg_t=0;
 /* the time of every note: the maps' own tempos, no gap at the change */
 {float at=0;int st;cm(1,O_MIDI);ui_sync();sg_on_=1;run_cmd(C_PLAY);while(sg_n_<200){run_block(32);sg_t+=32;if(sg_t%1024==0)ui_draw();}sg_on_=0;run_cmd(C_PLAY);look(64);
  /* map n's lantern sounds from its step n on, to the end of its bars */
  static const int MP[4]={1,2,3,1},BR[4]={1,2,1,1};int e=0,good=1,tot=0;for(i=0;i<4;i++){const float per=44100.f*15.f/(60+30*MP[i]);for(st=0;st<BR[i]*16;st++){if(st>=MP[i]-1){while(e<sg_n_&&sg_e[e].st!=0x90)e++;if(e<sg_n_){good&=fabsf(sg_e[e].t-at)<200;e++;tot++;}}at+=per;}}
  yes("  every note in time across three changes of map",good&&tot==77-0);if(!(good&&tot==77))printf("     %d notes\n",tot);}
 /* fresh: no signal of the last map walks on */
 nowp();for(k=0;k<400000&&!(ch_row==1&&ch_n==32);k++)look(1);n=nsig;for(k=0;k<400000&&ch_row==1;k++)look(1);yes("a new map starts fresh: its signals are its own, SHORE's sky goes on",n>0&&nsig<=1&&gen<=1&&run_sky==48);nowp();
 /* ONCE */
 ui_enc(K_4,1);M.mclk=1;log_[0]=0;nowp();k=0;while(playing&&k++<4000000)look(16);yes("ONCE: it stops at the end",!playing&&k<4000000&&mapn()==3&&strstr(log_,"FC.0.0")&&!strstr(strstr(log_,"FC.0.0"),"9"));look(64);M.mclk=0;nowp();yes("  PLAY again: from the top",mapn()==1&&ch_row==0);nowp();ui_enc(K_4,-1);
 ui_enc(K_1,1);ui_draw();nowp();yes("PLAY on the page: from the row in the frame",mapn()==2&&ch_row==1);nowp();ui_btn(B_GLO,1);ui_draw();nowp();yes("  anywhere else, from the top",mapn()==1);
 /* an edit while it plays */
 cur=5*16+9;ui_btn(B_REC,1);yes("a cell placed in map 1 while it plays",M.c[cur].type!=0);m=M;n=ch_row;for(int z_=0;z_<400000&&(ch_row==n);z_++)look(1);look(64);yes("  the next map has none of it",mapn()==2&&!M.c[5*16+9].type&&sv_parked(1));
 ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  UNDO stays with the map that plays",mapn()==2&&!M.c[5*16+9].type);
 for(int z_=0;z_<400000&&(ch_row!=0);z_++)look(1);look(64);yes("  round again: it is there",mapn()==1&&M.c[5*16+9].type&&!memcmp(&m.c[5*16+9],&M.c[5*16+9],2));sv_get(1,&g);yes("  what was saved is as it was",!g.c[5*16+9].type);
 for(i=0;i<9;i++){n=ch_row;for(int z_=0;z_<400000&&(ch_row==n);z_++)look(1);}nowp();
 ui_btn(B_GLO,1);ui_enc(K_SELECT,-40);while(from_())ui_enc(K_SELECT,-1);ui_enc(K_SELECT,0);
 for(k=0;k<13&&!(mapn()==1&&M.c[5*16+9].type);k++){ui_enc(K_SELECT,1);}yes("SELECT brings map 1 as you changed it",mapn()==1&&M.c[5*16+9].type);
 ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  FX: as it was saved",mapn()==1&&!M.c[5*16+9].type);ui_btn(B_FX,1);for(k=0;k<15;k++)ui_draw();ui_btn(B_FX,0);yes("    held: changed again",M.c[5*16+9].type!=0);
 ui_btn(B_SAVE,1);ui_btn(B_SAVE,0);look(6000);sv_get(1,&g);yes("  SAVE keeps it, and it is parked no more",g.c[5*16+9].type&&!sv_parked(1));
 for(k=0;k<4;k++)ui_btn(B_GLO,1);ui_btn(B_GLO,1);
 /* carrying a cell over the change */
 nowp();for(int z_=0;z_<400000&&(ch_row!=0);z_++)look(1);cur=1;ui_btn(B_EDIT,1);yes("a cell in your hand as the map goes",!M.c[1].type);for(int z_=0;z_<400000&&(ch_row==0);z_++)look(1);look(64);yes("  back where it was",mapn()==2&&!ui_carrying_()&&M.c[1].type==T_NONE&&!sv_parked(1));for(int z_=0;z_<400000&&(ch_row!=0);z_++)look(1);yes("    in its map",M.c[1].type==T_BELL);
 /* by hand: a map in the chain, one that isn't */
 look(64);{int was=0;ui_btn(B_GLO,1);while(from_()!=3){ui_enc(K_SELECT,1);if(++was>12)break;}yes("SELECT to map 3: the chain goes on from there",mapn()==3&&ch_row==2);n=ch_row;for(int z_=0;z_<400000&&(ch_row==n);z_++)look(1);yes("  its bars, then row 1",mapn()==1);
  while(from_()!=4){ui_enc(K_SELECT,1);if(++was>30)break;}yes("  map 4 is not in it: held",mapn()==4&&ch_row==CH_HELD);steps(40);yes("    for as long as you like",mapn()==4);
  for(k=0;k<4;k++)ui_btn(B_GLO,1);ui_enc(K_PRESETS,1);yes("PRESETS: a row, on the bar",mapn()==4);k=ch_n;steps(16-k%16+1);yes("  there",mapn()==1&&ch_row==0);ui_enc(K_PRESETS,1);ui_enc(K_PRESETS,1);for(k=0;k<400000&&ch_row==0;k++)look(1);yes("  two on",mapn()==3);ui_btn(B_GLO,1);}
 /* a map that has no place */
 nowp();ui_btn(B_GLO,1);while(from_())ui_enc(K_SELECT,-1);ui_enc(K_1,5);m=M;nowp();steps(40);yes("a starter map you changed: PLAY does not take it away",!memcmp(&m,&M,13)&&ch_row==CH_HELD);nowp();while(from_()!=2)ui_enc(K_SELECT,1);for(k=0;k<5;k++)ui_btn(B_GLO,1);
 /* the hands: a change that falls due while the panel is at work waits, and the beat after it is in time */
 nowp();for(int z_=0;z_<400000&&(ch_row!=0||ch_n<16);z_++)look(1);{const float per=44100.f*15.f/90;long t0=0;ch_hands++;for(k=0;k<(int)(per/32)+3&&mapn()==1&&!(ch_st==CH_READY&&ch_n==16&&k>(int)(per/32));k++){run_block(32);t0++;}yes("a change waits while the panel is at work",mapn()==1&&ch_row==0);ch_hands--;run_block(32);yes("  then comes at once",mapn()==2);log_[0]=0;}
 nowp();
 /* a MIDI clock, a late start */
 {int now=9000;ui_draw();ch_hands++;run_start_in(1);yes("a Start while the panel is at work: put off",!playing);ch_hands--;run_block(32);yes("  then it goes, from the first row",playing&&ch_row==0&&mapn()==1);nowp();ui_draw();run_start_in(1);for(i=0;i<6*16*4+7;i++){run_pulse_in(now);if(i==6*16){yes("a MIDI clock: the change on its bar",mapn()==2);}look(18);now+=21;}yes("  four bars on: row 1 again",mapn()==1&&ch_row==0);run_stop_in();look(64);run_start_in(0);look(64);yes("  Continue goes on",playing&&ch_row==0);run_stop_in();look(64);ms(700);}
 /* notes that are held, at the change: MIDI, Just Friends */
 chain_begin();ui_enc(K_4,-2);cm(1,O_MIDI);M.c[1].len=64;sv_put(1,&M,1);cm(2,O_JF);sv_put(2,&M,1);cm(1,O_MIDI);sv_get(1,&M);row_(0,1,0);row_(1,2,0);row_(2,0,0);look(700);
 crow_here=1;to_chain();ui_enc(K_4,1);look(700);crow();yes("Just Friends is set up before its map comes",strstr(log_,"ii.jf.mode(1)")!=0);log_[0]=0;nowp();for(int z_=0;z_<400000&&(mapn()==1);z_++)look(1);{char*p=log_,*q;int on=0,off=0;while((q=strstr(p,"90."))){on++;p=q+3;}p=log_;while((q=strstr(p,"80."))){off++;p=q+3;}yes("  the MIDI notes held are let go at the change",on>0&&off==on);}
 look(200);crow();yes("  its first note is there",strstr(log_,"ii.jf.play_voice(")!=0);{static char all[60000];int held=0;char*q;all[0]=0;strcpy(all,log_);for(int z_=0;z_<400000&&(mapn()==2);z_++){look(32);crow();strcat(all,log_);}look(64);crow();strcat(all,log_);for(k=1;k<=6;k++){char b[40],o[40],*l=0,*z=0;(void)o;(void)z;sprintf(b,"ii.jf.play_voice(%d,",k);for(q=all;(q=strstr(q,b));q++)l=q;if(l&&strncmp(strchr(l+strlen(b),','),",0)",3))held++;}yes("  and every voice of it is let go",!held);}
 nowp();crow_here=0;
 /* the editor: refused once the map has changed under it */
 {const uint8_t ask[]={0xF0,0x7D,'I','N',1,0xF7};sxn=0;tell(ask,6);m=M;ok=ui_take(&m)==1;nowp();n=ch_row;for(int z_=0;z_<400000&&(ch_row==n);z_++)look(1);look(64);g=M;m.bpm=77;ok&=ui_take(&m)==-1&&!memcmp(&g,&M,13);yes("the editor's old map is refused once the chain has moved on",ok);tell(ask,6);yes("  read again: taken",ui_take(&M)==1);nowp();}
 /* kept with the settings */
 for(i=0;i<16;i++)ch_rows[i]=1+i%8|(i%7)<<4;{uint8_t was[16];memcpy(was,ch_rows,16);ui_btn(B_SAVE,1);ui_btn(B_SAVE,0);look(6000);ui_boot();yes("sixteen rows, saved and back",!memcmp(was,ch_rows,16)&&ch_on_());look(1600);}
 /* full: eight maps, all the room taken; the chain still fits */
 {static map_t a;int r=SV_OK,fit=1;memset(chip_,255,SV_LEN);ui_boot();look(1600);for(n=1;n<=8;n++){map_clear();for(i=0;i<128;i++)if(i%8<3)any(&M.c[i],T_BELL);a=M;while((r=sv_put(n,&a,1))==SV_NOROOM){for(i=0;i<128&&!a.c[i].type;i++);if(i==128)break;a.c[i].type=0;}}
  yes("eight maps, no room left",sv_used(8)&&!sv_free());to_chain();for(i=0;i<16;i++)row_(i,1+i%8,i%7);ui_btn(B_SAVE,1);ui_btn(B_SAVE,0);look(6000);memset(ch_rows,0,16);ui_boot();for(i=0;i<16;i++)fit&=ch_rows[i]==(1+i%8|(i%7)<<4);for(n=1;n<=8;n++)fit&=sv_used(n);yes("  the chain fits beside them",fit);}
 /* no room to park: held, and FX has it */
 {memset(chip_,255,SV_LEN);ui_boot();look(1600);for(n=1;n<=3;n++){cm(n,O_MIDI);sv_put(n,&M,1);}sv_write();ui_boot();look(1600);to_chain();for(n=0;n<3;n++)row_(n,n+1,0);ui_enc(K_4,1);nowp();
  for(n=1;n<=2;n++){for(i=16;i<128;i++){any(&M.c[i],T_COURT);M.c[i].ports=0;}ui_enc(K_1,0);cur=127;for(k=0;k<5&&page_();k++)ui_btn(B_GLO,1);ui_btn(B_REC,1);m=M;k=ch_row;for(int z_=0;z_<400000&&(ch_row==k);z_++)look(1);look(64);}
  yes("two maps full of changes: no room for the second, the chain waits",ch_row==CH_HELD&&sv_parked(1)&&!sv_parked(2)&&mapn()==3);steps(40);yes("  held",mapn()==3);ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  FX: there it is, all of it",mapn()==2&&!memcmp(m.c,M.c,8*21)&&M.c[100].type==T_COURT);nowp();}
 /* anything at all, for a long time: what is in a place is only ever its own map */
 {int lost=0;map_t a[5];chain_begin();for(n=1;n<=4;n++)sv_get(n,&a[n]);to_chain();for(n=0;n<4;n++)row_(n,n+1,0);ui_enc(K_4,1);srand(5);for(i=0;i<20000;i++){k=rand()%40;if(k==7+B_SAVE)k=39;if(k<7)ui_enc(k,rand()%5-2);else if(k<20)ui_btn(k-7,1),ui_btn(k-7,0);else if(k<30)ui_key(rand()%27,1);else if(k==30&&!playing)run_cmd(C_PLAY);else if(k==31)run_crow_reset();if(i%64==0&&!playing)run_cmd(C_PLAY);look(rand()%9*8);if(M.scale>23||M.bpm<40)lost++;}
  if(playing)nowp();for(n=1;n<=4;n++){sv_get(n,&m);lost+=!same(&a[n],&m);}yes("20000 random touches with a chain: all in range, the saved maps as they were",!lost);}
 crow_here=0;chain_begin();memset(chip_,255,SV_LEN);ui_boot();look(1600);M.bpm=96;}
int main(void){
  setvbuf(stdout,0,_IOLBF,0);
  static float L[512],R[512]; int i,j; float pk=0; cell_t*c;
  map_clear();put(0,0,1,E_)->rate=16;put(3,0,3,W_|E_);put(7,0,3,W_);run(20);is("distance is time","2:3,0 6:7,0 18:3,0 ");
  M.c[0].late=3;run(12);is("LATE","5:3,0 9:7,0 ");
  map_clear();put(0,0,1,E_)->rate=99;put(4,0,1,W_)->rate=99;put(6,0,3,W_);run(9);is("head-on signals end","");
  map_clear();put(0,0,1,E_)->rate=99;put(3,0,3,N_);run(9);is("a closed port is a wall","");
  map_clear();put(0,1,1,E_)->rate=4;put(2,1,2,N_|S_);put(4,1,3,W_);put(2,3,3,N_);put(2,0,1,S_)->rate=99;run(9);is("gate: a shut side turns it","2:2,3 3:4,1 7:4,1 ");
  /* a gate's MODE. A fountain at W; lanterns at N, E, S, each a square away */
#define GATE(p,m) map_clear();put(0,3,1,E_)->rate=2;c=put(2,3,2,p);c->walk=m;put(2,2,3,S_);put(3,3,3,W_);put(2,4,3,N_)
  GATE(15,GT_ALL);run(4);is("gate, ALL: out of the three others","2:2,2 2:3,3 2:2,4 ");
  GATE(15,GT_TURNS);run(12);is("gate, TURN: one, clockwise from the top, never back","2:2,2 4:3,3 6:2,4 8:2,2 10:3,3 ");
  GATE(W_|E_|S_,GT_TURNS);run(10);is("  only the open ones","2:3,3 4:2,4 6:3,3 8:2,4 ");
  GATE(W_|N_,GT_TURNS);run(8);is("  one way on: always that","2:2,2 4:2,2 6:2,2 ");GATE(W_,GT_TURNS);run(8);is("  none: it ends there","");
  GATE(N_,GT_TURNS);run(10);is("  a shut side: over first, then by turns","2:3,3 4:2,4 6:3,3 8:2,4 ");
  GATE(15,GT_CHANCE);{int a=0,b=0,d=0,at=0,last=0,x,y,n,two=0;char*q=log_;run(606);while(sscanf(q,"%d:%d,%d %n",&at,&x,&y,&n)==3){a+=x==2&&y==2;b+=x==3;d+=x==2&&y==4;two+=at==last;last=at;q+=n;}printf("     %d %d %d\n",a,b,d);yes("gate, CHNC: one at a time, each about a third",!two&&a+b+d==302&&a>70&&b>70&&d>70);}
  map_clear();put(0,0,1,E_)->rate=99;put(2,0,5,W_);put(5,5,5,E_);put(7,5,3,W_);put(9,3,5,E_)->net=2;put(11,3,3,W_);run(9);is("bridge, same net only","3:7,5 ");
  syn_boot(44100,mem,sizeof mem);run_boot(44100);out_boot();own_boot();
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
  c->note[0]=7;run_cmd(C_PLAY);ms(200);crow();is("JF note: not while it wakes, 0.3 s","");ms(100);crow();is("  then, still held","ii.jf.play_voice(1,0.417,5)\n");ms(600);crow();is("JF let go after LEN, at its pitch","ii.jf.play_voice(1,0.417,0)\n");run_cmd(C_PLAY);ms(5);run_cmd(C_PLAY);ms(20);crow();is("  and awake: at once","ii.jf.play_voice(2,0.417,5)\n");ms(600);crow();run_cmd(C_PLAY);ms(5);
  c->out=O_WS;c->och=2;ms(30);crow();is("W/: JF back to its jacks, W/ plucked","ii.jf.play_voice(0,0,0) ii.jf.mode(0)\nii.pullup(true) ii.wsyn.ar_mode(1)\n");
  run_cmd(C_PLAY);ms(20);crow();is("W/ note","ii.wsyn.play_voice(2,0.417,5)\n");run_cmd(C_PLAY);ms(5);
  c->out=O_MIDI;c->och=1;M.mclk=0;M.cin=1;ms(30);crow();is("IN 1 on CLK","input[1].mode('change',1,0.1,'rising')\n");
  log_[0]=0;run_cmd(C_PLAY);ms(900);is("  waits for crow's clock","");
  crow_in_((const uint8_t*)"^^change(1,1)\n\r^^stre",21);ms(5);is("  an edge is a step","90.53.127 ");
  M.cin=0;run_cmd(C_PLAY);ms(30);crow();M.cclk=4;ms(30);crow();run_cmd(C_PLAY);ms(300);crow();is("CCLK: a pulse a step on OUT 4","output[4].action=pulse(0.01,5) output[4]()\noutput[4]()\n");run_cmd(C_PLAY);ms(5);M.cclk=0;
  ONE(3,O_CROW,CR_12);ms(30);crow();Own.glide=50;run_cmd(C_PLAY);ms(20);crow();is("CROW GLIDE","output[1].slew=0.25 output[1].volts=0 output[2]()\n");run_cmd(C_PLAY);ms(5);run_cmd(C_PLAY);ms(20);crow();is("  sent once","output[1].volts=0 output[2]()\n");run_cmd(C_PLAY);ms(5);Own.zero=60;run_cmd(C_PLAY);ms(20);crow();is("CROW 0 VOLTS: an octave up, a volt down","output[1].volts=-1 output[2]()\n");run_cmd(C_PLAY);ms(5);Own.zero=48;Own.glide=0;
  Own.in2=IN_RESET;M.cin=IN_KEY;ms(30);crow();is("the inputs","input[1].mode('stream',0.05)\ninput[2].mode('change',1,0.1,'rising')\n");crow_in_((const uint8_t*)"\n^^stream(1,0.5833)\n\r",21);ms(5);yes("  volts are the key",M.root==7);crow_in_((const uint8_t*)"^^stream(1,0.62)\n",17);ms(5);yes("  steady between two notes",M.root==7);
  run_cmd(C_PLAY);ms(900);{uint32_t g=gen;crow_in_((const uint8_t*)"^^change(2,1)\n",14);ms(5);yes("  a pulse on 2: from the top",g>2&&gen<=1);}run_cmd(C_PLAY);ms(5);Own.in2=0;M.cin=0;ms(30);crow();M.root=0;run_heard(0x90,69,9);yes("a note in: nothing, unless asked",!M.root);Own.kin=1;run_heard(0x90,69,9);yes("MIDI SETS KEY",M.root==9);Own.kin=0;M.root=0;
  /* MIDI clock in at 120 BPM (20.8 ms a pulse), our own BPM 60 */
  ONE(3,O_MIDI,1);M.c[0].rate=2;c->len=1;M.mclk=1;log_[0]=0;run_start_in(1);{int now=1000;for(i=0;i<25;i++){run_pulse_in(now);ms(21);now+=21;}}
  {int on=0;char*q=log_;while((q=strstr(q,"90."))){on++;q++;}printf("%s follows MIDI clock: %d notes in 5 steps, none sent back\n",on==3&&!strstr(log_,"F8")?"ok  ":"FAIL",on);if(on!=3||strstr(log_,"F8"))bad=1;}
  run_stop_in();
  {static uint8_t f[9000];static map_t was;int n,k;const uint8_t ask[]={0xF0,0x7D,'I','N',1,0xF7},take[]={0xF0,0x7D,'I','N',3,0xF7};
   ui_map(1);run_block(32);was=M;sxn=0;tell(ask,6);n=sxn;memcpy(f,sx,n);int nc=f[5];
   printf("%s the map read over USB: %d chunks\n",n==7+nc*71&&nc==49?"ok  ":"FAIL",nc);if(n!=7+nc*71)bad=1;
   ui_map(3);sxn=0;for(k=0;k<nc;k++){uint8_t*q=f+7+71*k;q[4]=2;tell(q,71);}tell(take,6);
   int ok=sx[sxn-2]==0&&sx[sxn-3]==0x13&&!memcmp(&was,&M,sizeof M);printf("%s  sent back: the same map\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   ui_btn(B_FX,1);ui_btn(B_FX,0);ok=M.home==3;printf("%s  UNDO takes it back\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   for(k=1;k<nc;k++)tell(f+7+71*k,71);tell(take,6);ok=sx[sxn-2]==1&&M.home==3;printf("%s  one with a part missing is refused\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   map_t junk;for(k=0;k<20000;k++){for(i=0;i<(int)sizeof junk;i++)((uint8_t*)&junk)[i]=rand();junk.ver=2;if(k%100==0){ui_take(&junk);run_cmd(k%200?C_PLAY:C_STEP);ui_draw();}run_block(32);}
   puts("ok     damaged maps are made safe");if(playing){run_cmd(C_PLAY);run_block(32);}}
  {extern uint8_t fb[];static uint8_t was[14400];int k,ok,moved=0,boat=0;  /* the landmarks and SHORE */
   ui_map(0);M.cin=0;cur=2*16+3;for(k=0;k<60;k++)ui_draw();ok=!inkd(fb[30*120+90]);ev_cell[cur]=8;ui_draw();ok=ok&&inkd(fb[30*120+90]);for(k=0;k<40;k++)ui_draw();ok=ok&&!inkd(fb[30*120+90]);
   printf("%s the lantern: dark, lit as a signal passes, dark again\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   for(k=0;k<4;k++)ui_btn(B_GLO,1);ui_draw();memcpy(was,fb,14400);ui_draw();ok=!memcmp(was,fb,14400)&&fb[58*120+60]==1;printf("%s SHORE: still while stopped\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   run_cmd(C_PLAY);for(k=0;k<200;k++){ms(33);ui_draw();moved+=memcmp(was,fb,14400)!=0;for(i=62;i<96;i++)for(j=40;j<60;j++)if(fb[i*120+j]==1&&fb[i*120+j+1]==1&&fb[i*120+j+2]==1&&fb[i*120+j+3]==1&&fb[i*120+j+4]==1&&fb[i*120+j+5]==1)boat++;}
   run_cmd(C_PLAY);run_block(32);ok=moved>50&&boat;printf("%s  playing, the signals walk it, and one crosses by boat\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   {static const char*const SUN[15]={"       #       ","       #       ","               ","   # ##### #   ","    ##   ##    ","   ##     ##   ","   #       #   ","## #       # ##","   #       #   ","   ##     ##   ","    ##   ##    ","   # ##### #   ","               ","       #       ","       #       "};   /* LANDSCAPE's, as its own code draws it */
    int x,y,a,b,at=0,moon=0,fish=0,air=0,runs=0;
    gen=208;ui_day=1;ui_draw();for(y=10;y<40;y++)for(x=0;x<105;x++){for(ok=1,a=0;a<15&&ok;a++)for(b=0;b<15;b++)if((fb[(y+a)*120+x+b]==1)!=(SUN[a][b]=='#')){ok=0;break;}at+=ok;}
    printf("%s  on paper Tessera's sun, cell for cell\n",at==1?"ok  ":"FAIL");if(at!=1)bad=1;
    ui_day=0;ui_draw();for(y=17;y<30;y++)for(x=50;x<70;x++)moon+=fb[y*120+x]==1;ok=moon>40&&moon<75;printf("%s  on black the moon in its place\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
    for(k=0;k<60;k++)ui_draw();for(k=0;k<2000;k++){memcpy(was,fb,14400);ui_draw();a=memcmp(was,fb,14400)!=0;if(a){fish++;if(!air)runs++;}air=a?48:air?air-1:0;}
    ok=runs==1&&fish>20&&fish<80;printf("%s  a long quiet: the fish, once (%d frames, %d jump)\n",ok?"ok  ":"FAIL",fish,runs);if(!ok)bad=1;
    ui_map(3);gen=208;for(k=0;k<60;k++)ui_draw();for(a=0,y=87;y<97;y++)for(x=0;x<120;x++)a+=fb[y*120+x]==2;ok=a>30;printf("%s  an empty city: the pine on its island\n",ok?"ok  ":"FAIL");if(!ok)bad=1;ui_map(0);gen=0;}
   {map_t m=M;ui_enc(K_1,9);ok=M.tide==TD_32;ui_enc(K_2,-9);ok&=M.deep==1;ui_enc(K_2,9);ok&=M.deep==3;ui_draw();ui_enc(K_1,-9);ok&=M.tide==TD_OFF;ui_btn(B_FX,1);ui_btn(B_FX,0);ui_btn(B_FX,1);ui_btn(B_FX,0);M.deep=M.tide=0;ui_enc(K_3,3);ui_enc(K_4,2);ok&=!memcmp(&m,&M,sizeof m);}ui_btn(B_GLO,1);ui_btn(B_GLO,1);printf("%s  KNOB 1 is TIDE, KNOB 2 DEEP, the others change nothing\n",ok?"ok  ":"FAIL");if(!ok)bad=1;}
  {static const uint32_t T[]={0xFF9028,0xF0F0F0,0x60FF80,0x88C0FF,0xC096FF,0xFFB0D8,0xFFD020,0xFF58B0,0xFF7064,0x40E0D0,0x00E6FF,0xFF5AE6,0xB4FF00,0xFF8C00,0x643C08,0,0x105422,0x1E328C,0x642882,0x8C102E,0x005054,0x222222};uint16_t ui_pal(int);int k,q,j,ok=1,one=1,n=0;  /* Tessera's colours */
   for(ui_day=0;ui_day<2;ui_day++)for(k=0;k<13;k++){ui_look=k;ok&=ui_rgb(0)==(ui_day?0xECE8DCu:0u)&&ui_pal(1)!=ui_pal(0)&&ui_pal(2)!=ui_pal(1)&&ui_pal(3)!=ui_pal(2)&&ui_pal(3)!=ui_pal(0);for(q=1;q<10;q++){if(q==2||q==3)continue;for(j=0;j<22&&T[j]!=ui_rgb(q);j++);ok&=j<22;ok&=ui_rgb(q)!=ui_rgb(0);}
    if(k<9)for(q=4;q<16;q++)one&=ui_rgb(q)==ui_rgb(q<10?1:2);else{for(n=0,q=4;q<10;q++)for(j=4;j<q;j++)n+=ui_rgb(q)==ui_rgb(j);ok&=n<=(ui_day&&k==10);}}
   yes("nine inks and four mosaics, day and night: only Tessera's colours",ok);yes("  in one ink, one ink and its two dims only",one);ui_day=ui_look=0;}
  {static map_t m;int k,n=0,ok;uint8_t p;   /* the settings: HOME held */
   memset(chip_,255,SV_LEN);ui_boot();for(k=0;k<90;k++)ui_draw();cur=2*16+3;p=M.c[cur].ports;ui_btn(B_HOME,1);ok=M.c[cur].ports==p;ui_btn(B_HOME,0);yes("HOME tapped: the left port, when it is let go",ok&&M.c[cur].ports==(p^W_));ui_btn(B_HOME,1);ui_btn(B_HOME,0);
   m=M;held();ui_draw();yes("HOME held: the settings, the port as it was",M.c[cur].ports==p&&fb[13*120]==1);
   for(k=0;k<13;k++){n+=ui_look==k;ui_enc(K_2,1);ui_draw();}yes("  COLOR: thirteen, and round",n==13&&!ui_look);
   ui_enc(K_1,1);ui_btn(B_OCTU,1);ui_btn(B_OCTU,0);ok=ui_day==1;ui_enc(K_1,-1);for(k=0;!k||ui_look;k++)ui_enc(K_2,1);yes("  by day the ten that differ",ok&&k==10);
   row(SU_HOST);ui_enc(K_2,1);ok=host_wants==1;ui_enc(K_2,-1);ui_enc(K_PRESETS,1);ui_enc(K_2,1);ui_btn(B_OCTD,1);row(SU_CCLK);ui_enc(K_2,1);ui_enc(K_2,1);ui_btn(B_OCTD,1);row(SU_IN1);ui_enc(K_2,1);yes("  the host and the three clocks",ok&&!host_wants&&M.mclk&&M.cclk==2&&M.cin==1);ui_btn(B_OCTD,1);yes("  OCT-: the first list",row_at()==SU_WIRES);
   {static const struct{uint8_t r,n;uint8_t*v;}V[]={{SU_ACCEL,2,&Own.accel},{SU_LIGHTS,7,&Own.lights},{SU_DARK,5,&Own.dark},{SU_IDLE,2,&Own.idle},{SU_KIN,2,&Own.kin},{SU_KCH,17,&Own.kch},{SU_GLIDE,21,&Own.glide},{SU_ZERO,61,&Own.zero},{SU_IN1,5,&M.cin},{SU_IN2,5,&Own.in2}};int fine=1,q,was_,top,i;for(q=0;q<10;q++){row(V[q].r);was_=*V[q].v;for(i=0;i<70;i++)ui_enc(K_2,-1);for(i=0;i<V[q].n-1;i++){ui_enc(K_2,1);ui_draw();}top=*V[q].v;ui_enc(K_2,1);fine&=*V[q].v==top;ui_enc(K_2,-1);fine&=*V[q].v!=top;for(i=0;i<70;i++)ui_enc(K_2,-1);for(i=0;i<70&&*V[q].v!=was_;i++)ui_enc(K_2,1);fine&=*V[q].v==was_;if(V[q].r>=SU_HOST)ui_btn(B_OCTD,1);if(!fine){printf("     row %d\n",V[q].r);break;}}yes("  every row, end to end",fine);}
   row(SU_MON);ui_enc(K_2,1);ui_draw();ui_enc(K_2,1);ui_enc(K_1,3);yes("  MONITOR",fb[9*120]==1&&fb[(11+60)*120]!=1);ui_btn(B_OCTD,1);yes("    and back",row_at()==SU_MON);
   Own.accel=0;Own.lights=3;Own.dark=2;Own.idle=1;Own.kin=1;Own.kch=5;Own.glide=40;Own.zero=60;Own.in2=IN_RESET;M.cin=IN_KEY;Own.user[0]=0x91;Own.user[1]=4;
   ui_look=9;wr=0;ui_btn(B_SAVE,1);yes("  SAVE keeps them, and no map",wr==1&&!sv_last()&&M.c[cur].ports==p);
   ui_btn(B_OCTD,1);ui_draw();yes("  OCT-: back to the map, which is as it was",fb[13*120]!=1&&!memcmp(m.c,M.c,sizeof m.c));
   ui_map(1);ui_btn(B_FX,1);ui_btn(B_FX,0);yes("  another map leaves them",M.mclk&&M.cclk==2&&M.cin==IN_KEY);
   ui_look=ui_day=0;M.mclk=M.cclk=M.cin=0;ui_boot();yes("  power-on: they are back",ui_look==9&&ui_day==1&&M.mclk==1&&M.cclk==2&&M.cin==IN_KEY);yes("    and the FM-1's own, and USER",!Own.accel&&Own.lights==3&&Own.dark==2&&Own.idle&&Own.kin&&Own.kch==5&&Own.glide==40&&Own.zero==60&&Own.in2==IN_RESET);{uint8_t w=M.scale;M.scale=SC_USER;yes("    USER's notes",scale_()[0]==4&&scale_()[4]==10);M.scale=w;}
   {int q;for(q=0;q<8;q++){map_clear();for(k=0;k<30;k++)any(&M.c[k],T_BELL);sv_put(1+q,&M,0);}held();ui_btn(B_SAVE,1);Own.glide=0;ui_boot();yes("    and with eight maps beside them",Own.glide==40&&sv_used(8));memset(chip_,255,SV_LEN);ui_boot();ui_look=9;ui_day=1;}

   chip_[14]=0x7f;chip_[0]^=1;ui_boot();yes("  a sector of something else: Insular's own start",!ui_look&&!ui_day&&!M.mclk&&!M.cclk&&!M.cin&&Own.accel&&Own.zero==48);wr=0;held();ui_btn(B_SAVE,1);ok=!wr;ui_btn(B_SAVE,1);yes("  SAVE there asks first",ok&&wr==1);
   for(k=0;k<10;k++)ui_enc(K_1,1);ui_btn(B_OCTU,1);ui_btn(B_OCTU,0);ui_draw();ok=fb[13*120]!=1;ui_enc(K_1,1);ui_draw();ui_enc(K_1,1);ui_draw();ui_btn(B_OCTD,1);ui_draw();yes("  ABOUT and back",ok&&row_at()==SU_ABOUT);p=M.c[cur].ports;ui_btn(B_SEL,1);ui_draw();yes("  a port's button: to the map, and opens nothing",row_at()==255&&M.c[cur].ports==p);
   {uint8_t was=M.scale,seen[NSCALES]={0};ui_btn(B_GLO,1);ui_enc(K_3,-99);for(n=k=0;k<NSCALES;k++){n+=!seen[M.scale]++;ui_draw();ui_enc(K_3,1);}yes("23 scales and USER on the knob, each once",n==NSCALES);M.scale=SC_USER;M.root=2;cur=5;ui_key(9,1);ok=scale_()[0]==7;ui_key(12,1);yes("  USER: the root stays, a key puts a note in, the cursor stays",ok&&scale_()[0]==8&&cur==5);ui_draw();{extern uint8_t led_key[];yes("    the keys show them",led_key[9]==2&&led_key[12]==1&&!led_key[10]);}ui_key(12,1);M.root=0;M.scale=was;
    {static const uint8_t G[4]={0,11,17,SC_USER};int n2=0,q;uint8_t s2[NSCALES]={0};ui_btn(B_GLO,1);ui_enc(K_1,-9);ui_enc(K_1,-9);ui_enc(K_1,-9);ui_enc(K_1,-9);ok=1;for(q=0;q<4;q++){ok&=M.scale==G[q];ui_enc(K_1,1);}yes("  SCALE: the groups, each from its first",ok&&M.scale==SC_USER);ui_key(13,1);yes("    USER: the keys work here too",scale_()[0]==8);ui_key(13,1);
     ui_enc(K_2,-99);ok=1;for(q=0;q<NSCALES;q++){n2+=!s2[M.scale]++;ui_draw();for(k=n=0;k<7;k++)n+=fb[(13+9*k)*120+49]==1;ok&=n==1;ui_enc(K_2,1);}yes("    every one, its row lit",ok&&n2==NSCALES);M.scale=was;for(k=0;k<4;k++)ui_btn(B_GLO,1);ui_btn(B_GLO,1);}
    for(k=0;k<5;k++)ui_btn(B_GLO,1);}
   for(k=0;k<90;k++)ui_draw();ui_btn(B_GLO,1);M.bpm=100;ui_spin=5;ui_enc(K_1,2);ok=M.bpm==110;M.root=3;ui_enc(K_2,1);yes("KNOB ACCEL: BPM goes further, ROOT a step",ok&&M.root==4);ui_spin=1;for(k=0;k<5;k++)ui_btn(B_GLO,1);
   Own.idle=1;for(k=0;k<1900;k++)ui_draw();yes("IDLE: SHORE after a minute",fb[58*120+60]==1);p=(uint8_t)cur;ui_enc(K_PRESETS,3);ui_draw();yes("  a knob only takes it away",cur==p&&fb[109*120]==1);for(k=0;k<1900;k++)ui_draw();ui_btn(B_REC,1);ui_draw();yes("  and a button",M.c[cur].type!=T_NONE||cur==p);Own.idle=0;
   memset(chip_,255,SV_LEN);ui_boot();ui_map(0);}
  saves();old_test();tide_test();cargo_test();whole_test();gates();modes();doors_();sounds();chains();fuzz=1;ui_boot();srand(1);
  {extern uint8_t fb[];int k,ok,n0=0,n1=0;map_t m;   /* PRESETS and ALGORITHM are the map's two axes; SELECT picks */
   ui_map(0);cur=2*16+3;m=M;ui_enc(K_PRESETS,2);ok=cur==2*16+5;ui_enc(K_ALGO,3);ok=ok&&cur==5*16+5;ui_enc(K_PRESETS,99);ui_enc(K_ALGO,99);ok=ok&&cur==127&&!memcmp(&m,&M,sizeof m);
   cur=2*16+3;ui_enc(K_SELECT,1);ok=ok&&cur==2*16+3&&M.c[cur].type==T_COURT;ui_enc(K_SELECT,-1);ok=ok&&M.c[cur].type==T_BELL;
   ui_btn(B_GLO,1);ui_enc(K_SELECT,1);ok=ok&&M.home==1;for(k=0;k<5;k++)ui_btn(B_GLO,1);
   printf("%s PRESETS across, ALGORITHM down, SELECT the kind of cell; on CITY SELECT the map\n",ok?"ok  ":"FAIL");if(!ok)bad=1;
   ui_map(0);cur=2*16;for(k=0;k<60;k++)ui_draw();for(i=15;i<23;i++)for(j=94;j<116;j++)n0+=inkd(fb[i*120+j]);ev_cell[cur]=8;ui_draw();for(i=15;i<23;i++)for(j=94;j<116;j++)n1+=inkd(fb[i*120+j]);
   ok=!n0&&n1>20;for(k=0;k<40;k++)ui_draw();for(n1=0,i=15;i<23;i++)for(j=94;j<116;j++)n1+=inkd(fb[i*120+j]);ok=ok&&!n1;
   printf("%s the fountain: its water leaps as a signal leaves, and drops back\n",ok?"ok  ":"FAIL");if(!ok)bad=1;}
  for(i=0;i<300000;i++){int r=rand()%20;if(r<8)ui_key(rand()%27,1);else if(r<13){int b=rand()%14;ui_btn(b,1);if(rand()%8)ui_btn(b,0);if(b==B_HOME&&rand()%9==0)held();}else ui_enc(rand()%7,rand()%9-4);
    if(i%7==0)crow_here=rand()%9>0;if(i%50==0)run_pulse_in(i);if(i%3==0)run_block(32*(1+rand()%200));if(i%5==0){uint8_t b[64];crow_take_(b,64);}if(i%40==0)ui_draw();
    if(i%200==0){syn_run(L,R,512,20000,.9f,1.f,1.f);for(j=0;j<512;j++){float a=L[j]<0?-L[j]:L[j];if(a>pk)pk=a;if(!(a<=1.01f)){puts("FAIL audio");return 1;}}}
    if(cur<0||cur>127){puts("FAIL cursor");return 1;}}
  /* another host's rate (Andamento: 48 kHz): a step's length in ms the same */
  swing_test();
  run_boot(48000);M.bpm=60;run_block(32);if(out_step_ms()!=250){printf("FAIL 48 kHz: a 16th at 60 BPM is %u ms\n",(unsigned)out_step_ms());bad++;}else puts("ok   48 kHz: a 16th at 60 BPM is still 250 ms");
  run_boot(44100);M.bpm=60;run_block(32);if(out_step_ms()!=250){puts("FAIL 44.1 kHz step");bad++;}
  printf("ok   300000 random moves, peak %.2f, map_t %zu B\n",pk,sizeof(map_t));
  puts(bad?"FAILED":"all passed");return bad;}
