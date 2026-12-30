#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);for(int k=2;k<c;k++){start(strtol(v[k],0,16));for(int y=0;y<8;y++){for(int x=0;x<8;x++)printf("%02X ",g_mapper.ciram[0x3c0+y*8+x]);printf("\n");}printf("pal ");for(int i=0;i<16;i++)printf("%02X ",g_ppu.palette[i]);printf(" live %d 5C=%02X\n",live(),g_mapper.wram[0x42]);}}
