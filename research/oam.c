#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);long n[64]={0},f=0;for(int r=0;r<63;r++){if(!start(r))continue;srand(r);int hold=0,d=7;int a[64]={0};for(int i=0;i<300;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%100;d=rand()%2?7:6;}B[d]=1;retro_run();if(!live())continue;f++;for(int o=1;o<64;o++){uint8_t*q=g_mapper.oam+o*4;if(q[0]<246&&q[3]<4){n[o]++;a[o]++;if(a[o]==1)printf("r%02X i%d oam%d y%d x%d t%02X a%02X\n",r,i,o,q[0],q[3],q[1],q[2]);}}}
 for(int o=1;o<64;o++)if(a[o]>200)printf("   ROOM %02X constant oam%d %d/300\n",r,o,a[o]);}}
