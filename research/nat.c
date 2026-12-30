#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);for(int k=3;k<c;k++){int r=strtol(v[k],0,16);start(r);char p[99];sprintf(p,"%s_%02X.ppm",v[2],r);ppm(p,g_native_fb,256,240);printf("%02X spr0 y=%d x=%d t=%02X; $01=%02X page%d\n",r,g_mapper.oam[0],g_mapper.oam[3],g_mapper.oam[1],g_mapper.wram[1],g_mapper.nametable_page);}}
