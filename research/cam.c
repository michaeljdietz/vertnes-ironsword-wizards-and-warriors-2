#include "h.h"
static int e02,e03,ey,ex,ecc,got;
static void xhook(ww_cpu_t*c){if(c->pc==0xFFDD&&!got){uint8_t*w=g_mapper.wram;e02=w[2];e03=w[3];ey=w[0x55]|w[0x56]<<8;ex=w[0x53]|w[0x54]<<8;ecc=(int8_t)w[0xcc];got=1;}}
/* run a frame then look at PPU scroll actually used at line 100 of the next frame */
int main(int c,char**v){init(v[1]);for(int k=2;k<c;k++){int r=strtol(v[k],0,16);if(!start(r))continue;srand(r);int hold=0,d=7;long n=0,xy=0,s03=0,s02=0,x0=0;int hist[256]={0},hx[256]={0},r42=g_mapper.wram[0x42];int pcy=-1;int ccs=0,moved=0;
 for(int i=0;i<1500;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%100;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;got=0;
  retro_run();if(!live()||g_mapper.wram[0x42]!=r42)break;int a3=e03,a2=e02,ay=ey,ax=ex,ac=ecc;int sy=g_ppu.scroll_y,sx=g_ppu.scroll_x; /* set during this NMI, for next frame */
  n++;if(sy==a3)s03++;if(sx==a2)s02++;hist[((sy-(ay%240))%240+240)%240]++;if((ax&255)==sx)x0++;if(ac)ccs++;if(pcy>=0&&pcy!=ay)moved++;pcy=ay;}
 printf("%02X n=%ld sy==$03@entry %ld sx==$02 %ld sx==camx %ld ccframes %d ymoved %d | sy-cam:",r,n,s03,s02,x0,ccs,moved);for(int k=0;k<240;k++)if(hist[k])printf(" %d:%d",k,hist[k]);printf("\n");}}
