#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);for(int k=2;k<c;k++){int r=strtol(v[k],0,16);if(!start(r)){printf("dead\n");continue;}uint8_t*w=g_mapper.wram;
printf("%02X: 40/41=%02X %02X cam x=%02X%02X y=%02X%02X page=%d  46=%02X ef=%02X c4=%02X 37-3c=%02X%02X%02X%02X%02X%02X | 02,03=%02X %02X cc=%02X | 3e0:",r,w[0x40],w[0x41],w[0x54],w[0x53],w[0x56],w[0x55],g_mapper.nametable_page,w[0x46],w[0xef],w[0xc4],w[0x38],w[0x37],w[0x3a],w[0x39],w[0x3c],w[0x3b],w[2],w[3],w[0xcc]);for(int i=0x3e0;i<0x415;i++)printf("%02X ",w[i]);printf("\n");}}
