#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);for(int r=0;r<63;r++){if(!start(r))continue;srand(r);uint8_t a0[64];memcpy(a0,g_mapper.ciram+0x3c0,64);int ch=0,vals[256]={0},i;int r42=g_mapper.wram[0x42];int hold=0,d=7;
 for(i=0;i<2000;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%150;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;retro_run();if(!live()||g_mapper.wram[0x42]!=r42)break;if(memcmp(a0,g_mapper.ciram+0x3c0,64)){ch++;memcpy(a0,g_mapper.ciram+0x3c0,64);}}
 for(int k=0;k<64;k++)vals[a0[k]]++;printf("%02X/%02X changes %d frames %d:",r,r42,ch,i);for(int k=0;k<256;k++)if(vals[k])printf(" %02Xx%d",k,vals[k]);printf("\n");}}
