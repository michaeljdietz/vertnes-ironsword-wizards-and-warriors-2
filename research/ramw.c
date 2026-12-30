#include "h.h"
static uint8_t W2[2048];static int spmin=255;
static void xhook(ww_cpu_t*c){static uint8_t prev[36];uint8_t*w=g_mapper.wram;if(c->sp<spmin)spmin=c->sp;
 for(int a=0x447;a<=0x450;a++)if(w[a])W2[a]=1;for(int a=0x454;a<=0x45d;a++)if(w[a])W2[a]=1;for(int a=0x680;a<=0x6ff;a++)if(w[a])W2[a]=1;}
int main(int c,char**v){init(v[1]);int hold=0,d=7;for(int r=-1;r<63;r++){int fr=r<0?6000:1500;start(r);srand(r+5);for(int i=0;i<fr;i++){memset(B,0,16);if(r>=0){if(hold--<=0){hold=30+rand()%150;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;if(i%70<9)B[0]=1;if(rand()%900==0)B[3]=1;}retro_run();}}
 for(int a=0;a<2048;a++)if(W2[a])printf("%03X ",a);printf("\nspmin %02X\n",spmin);}
