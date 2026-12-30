#include "h.h"
static int on;static unsigned wr[16][65536];static uint16_t last[8];
static void xhook(ww_cpu_t*c){if(!on)return;int bk=g_mapper.active_bank&7;uint8_t*w=g_mapper.wram;uint8_t op=c->pc<0x8000?w[c->pc&2047]:ww_axrom_read_prg(&g_mapper,c->pc);
 uint8_t l=c->pc<0x8000?w[(c->pc+1)&2047]:ww_axrom_read_prg(&g_mapper,c->pc+1),h=c->pc<0x8000?w[(c->pc+2)&2047]:ww_axrom_read_prg(&g_mapper,c->pc+2);
 if((op==0x8D||op==0x8E||op==0x8C)&&l==7&&h==0x20){uint16_t v=g_ppu.vram_addr&0x3ff;if((g_ppu.vram_addr&0x3000)==0x2000&&v>=0x3c0)wr[bk][c->pc]++;}}
int main(int c,char**v){init(v[1]);on=1;start(strtol(v[2],0,16));for(int i=0;i<600;i++){memset(B,0,16);B[7]=1;if(i%50<25)B[8]=1;retro_run();}
 for(int b=0;b<8;b++)for(int i=0;i<65536;i++)if(wr[b][i])printf("B%d:$%04X %u\n",b,i,wr[b][i]);}
