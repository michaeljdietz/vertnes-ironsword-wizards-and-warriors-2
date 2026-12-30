#include "h.h"
/* for each forced room: which room is actually live, and for how long the forced one ran */
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);for(int r=0;r<63;r++){int ok=start(r);if(g_mapper.wram[0x42]!=r)printf("%02X->%02X ",r,g_mapper.wram[0x42]);}printf("\n");}
