#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);int rs[]={0,3,0xB,0x11,0x15,0x3E,0x20};for(int z=0;z<7;z++){start(rs[z]);printf("%02X:",rs[z]);for(int y=172;y<190;y++){int n=0;for(int x=0;x<256;x++)n+=(g_native_fb[y*256+x]&0xffffff)!=(g_native_fb[y*256+255]&0xffffff);printf(" %d:%d/%06X",y,n,g_native_fb[y*256+128]&0xffffff);}printf("\n");}}
