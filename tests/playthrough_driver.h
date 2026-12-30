#define SUITE_NO_MAIN
#include "map_exact_suite.c"
#include <stdarg.h>
static int px,py,own_=0,fr_,lastroom=-1,verbose=1,shotn=0;static const char*tag="p";static uint8_t *W;
static FILE*lg;static void logf_(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);va_end(a);}
static void ppmv(const char*n){char q[99];sprintf(q,"out/%s.ppm",n);FILE*f=fopen(q,"wb");fprintf(f,"P6\n256 344\n255\n");for(int i=0;i<256*344;i++){uint32_t t=g_fb[i];fputc(t>>16,f);fputc(t>>8,f);fputc(t,f);}fclose(f);}
static long badf;static int cheat=1;static void(*onframe)(void);
static void step1(void){W=g_mapper.wram;if(cheat&&live()){W[0x6a]=0xff;W[0x6b]=0xff;W[0x6c]=9;}
 int r0=W[0x42];if(!cheat||live()){long b=check_frame();if(b){badf++;if(badf<12)logf_("  !! f%d room %02X %ld wrong px\n",fr_,W[0x42],b);}}else retro_run();fr_++;
 if(W[0x42]!=lastroom){if(verbose)logf_("f%d room %02X -> %02X at %d,%d state %02X F0=%02X F1=%02X F2=%02X F3=%02X F7=%02X 70=%02X 44=%02X\n",fr_,lastroom,W[0x42],W[0x213]|W[0x226]<<8,W[0x24c]|W[0x25f]<<8,W[0x2be],W[0xf0],W[0xf1],W[0xf2],W[0xf3],W[0xf7],W[0x70],W[0x44]);lastroom=W[0x42];}
 if(onframe)onframe();}
static void btn(int b){if(b>=0)g_btn[b]=1;}
static void idle(int n,int b){for(int i=0;i<n;i++){memset(g_btn,0,16);if(b>=0)g_btn[b]=1;step1();}}
static void tap(int b){idle(4,b);idle(12,-1);}
static void cur(void){px=W[0x213]|W[0x226]<<8;py=W[0x24c]|W[0x25f]<<8;}
/* drag to x,y with small steps; stops when the room changes. returns 1 on arrival */
static int SPD=4;
static int go(int x,int y,int hold){int r=W[0x42];cur();for(int i=0;i<3000;i++){if(W[0x42]!=r)return 0;if(!live()){idle(1,-1);continue;}{int cx=rd16(W,0x53),cy=rd16(W,0x55),mx=W[0x40]*256,my=W[0x41]*256+64;for(int k=0;k<SPD;k++){int nx=px+(px<x)-(px>x),ny=py+(py<y)-(py>y);
  int tl=W[0x42]==0x3b?W[0x4e]-8:50,bl=140;if(nx>px&&nx-cx>0xa8&&cx<mx)nx=px;if(nx<px&&nx-cx<0x58&&cx>0)nx=px;if(ny>py&&ny-cy>bl&&cy<my)ny=py;if(ny<py&&ny-cy<tl&&cy>0)ny=py;px=nx;py=ny;}}
  put_player(px,py);memset(g_btn,0,16);if(i%16<4)g_btn[0]=1;step1();if(px==x&&py==y)break;}
 if(px!=x||py!=y)logf_("   (stuck at %d,%d on the way to %d,%d in room %02X, cam %d,%d)\n",px,py,x,y,W[0x42],rd16(W,0x53),rd16(W,0x55));
 for(int i=0;i<hold;i++){if(W[0x42]!=r)return 0;if(live())put_player(x,y);memset(g_btn,0,16);step1();}return 1;}
static void waitlive(int max){for(int i=0;i<max&&!live();i++)idle(1,(i>60&&i%40<4)?(i%80<40?0:3):-1);}
static void newgame(void){struct retro_game_info g;memset(&g,0,sizeof g);g.data=g_rom;g.size=g_rom_len;retro_load_game(&g);g_cpu.pc_hook=hook;g_warped=1;W=g_mapper.wram;for(int i=0;i<1500&&!(live()&&i>700);i++){memset(g_btn,0,16);if(i>=450&&i<600&&i%60<4)g_btn[3]=1;step1();}}
static void ents(void){logf_("   ents:");for(int s=0;s<19;s++)if(W[0x2be + s])logf_(" %d:%02X/%02X/%02X@%d,%d",s,W[0x2be + s],W[0x2f7 + s],W[0x30a+s],W[0x213+s]|W[0x226+s]<<8,W[0x24c+s]|W[0x25f+s]<<8);logf_("\n");}
static char errs[4000];
static int door(int x,int y,int want){int r=W[0x42];waitlive(3000);go(x,y,0);for(int i=0;i<400&&W[0x42]==r;i++){if(live())put_player(x,y);memset(g_btn,0,16);if(i>100&&i%40<10)g_btn[i%80<40?5:4]=1;step1();}int ok=W[0x42]!=r;logf_("   door %02X@%d,%d -> %02X %s\n",r,x,y,W[0x42],!ok?"NO CHANGE":(want>=0&&W[0x42]!=want)?"(unexpected)":"ok");waitlive(3000);idle(40,-1);return ok;}
static void take(int x,int y,const char*n){waitlive(3000);uint8_t f1=W[0xf1],f7=W[0xf7];go(x,y,30);go(x,y-8,20);go(x,y+8,20);waitlive(4000);idle(30,-1);logf_("   take %s@%d,%d room %02X F1 %02X->%02X F7 %02X->%02X 70 %02X | F3 %02X eq %02X %02X %02X\n",n,x,y,W[0x42],f1,W[0xf1],f7,W[0xf7],W[0x70],W[0xf3],W[0x67],W[0x68],W[0x69]);}
static int spell(int v){for(int i=0;i<14&&W[0xf3]!=v;i++){memset(g_btn,0,16);g_btn[2]=1;for(int k=0;k<4;k++)step1();idle(16,-1);}logf_("   selected F3=%02X (want %02X)\n",W[0xf3],v);return W[0xf3]==v;}
static int boss(int xa,int xb,int y,int maxf,int hp){int r=W[0x42],c0=W[hp];int i;for(i=0;i<maxf&&W[0x42]==r&&(W[hp]||W[hp+3]*0);i++){memset(g_btn,0,16);int s=(i/240)%2;if(live())put_player(s?xb:xa,y);g_btn[s?7:6]=i%24==20;if(i%24<8)g_btn[0]=1;step1();}
 logf_("   guardian room %02X: hits left %02X->%02X after %d frames\n",r,c0,W[hp],i);for(int k=0;k<1500&&W[0x42]==r;k++)idle(1,-1);waitlive(3000);idle(30,-1);return W[0x42]!=r;}
/* fight on the ground with natural physics: walk to x, jump and cast */
static int fight(int x,int face,int maxf,int hp){int r=W[0x42],c0=W[hp],i,last=c0,sinceHit=0;for(i=0;i<maxf&&W[0x42]==r&&W[hp];i++){cur();memset(g_btn,0,16);if(px<x-3)g_btn[7]=1;else if(px>x+3)g_btn[6]=1;else if(i%40<2)g_btn[face]=1;if(W[0x2be]==1&&i%50<4||W[0x2be]==2&&i%50<22)g_btn[8]=1;if(i%14<5)g_btn[0]=1;step1();if(W[hp]!=last){last=W[hp];}}
 logf_("   guardian room %02X: hits left %02X->%02X after %d frames\n",r,c0,W[hp],i);return !W[hp];}
/* hold the knight at a spot as if standing there, and cast; tries several spots */
static int hover(int (*P)[3],int n,int fr,int hp){int r=W[0x42];for(int t=0;t<n&&W[hp]&&W[0x42]==r;t++){int c0=W[hp];go(P[t][0],P[t][1],0);for(int i=0;i<fr&&W[hp]&&W[0x42]==r;i++){memset(g_btn,0,16);if(live()){put_player(P[t][0],P[t][1]);if(W[0x2be]==2||W[0x2be]==3||W[0x2be]==7)W[0x2be]=1;W[0x272]=W[0x285]=0;}if(i%40>=37)g_btn[P[t][2]]=1;if(i%40<30&&i%14<5)g_btn[0]=1;step1();if(i%14==9&&t<0)ents();}
 logf_("   spot %d,%d face %d: %02X->%02X\n",P[t][0],P[t][1],P[t][2],c0,W[hp]);}return !W[hp];}
