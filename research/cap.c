#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);for(int r=0;r<64;r++){int ok=start(r);uint8_t*w=g_mapper.wram;printf("%02X live=%d sx=%02X sy=%02X r42=%02X ctrl0=%02X page=%d\n",r,ok,w[2],w[3],w[0x42],w[0],g_mapper.nametable_page);if(ok){char p[200];snprintf(p,200,"%s_%02X.ppm",v[2],r);ppm(p,g_fb,256,344);}}}
