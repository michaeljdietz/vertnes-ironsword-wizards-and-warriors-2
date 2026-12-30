#include "h.h"
/* who reads a bank range: args rom room bank lo hi */
static int b0,lo,hi,on;static unsigned pcs[8][65536];
static void xhook(ww_cpu_t*c){if(!on)return;int bk=g_mapper.active_bank&7;uint8_t op=ww_axrom_read_prg(&g_mapper,c->pc);uint16_t a=ww_axrom_read_prg(&g_mapper,c->pc+1)|ww_axrom_read_prg(&g_mapper,c->pc+2)<<8;uint16_t ea=0;uint8_t z=a;uint8_t*w=g_mapper.wram;
 if(c->pc<0x8000){op=w[c->pc&2047];a=w[(c->pc+1)&2047]|w[(c->pc+2)&2047]<<8;z=a;}
 if(op==0xB1)ea=(w[z]|w[(uint8_t)(z+1)]<<8)+c->y;else if(op==0xBD||op==0xBC)ea=a+c->x;else if(op==0xB9||op==0xBE)ea=a+c->y;else if(op==0xAD)ea=a;
 if(bk==b0&&ea>=lo&&ea<=hi)pcs[bk][c->pc]++;}
int main(int c,char**v){init(v[1]);b0=atoi(v[3]);lo=strtol(v[4],0,16);hi=strtol(v[5],0,16);on=1;start(strtol(v[2],0,16));for(int i=0;i<900;i++){memset(B,0,16);B[(i/220)%2?6:7]=1;if(i%50<25)B[8]=1;retro_run();}
 for(int b=0;b<8;b++)for(int i=0;i<65536;i++)if(pcs[b][i])printf("B%d:$%04X %u\n",b,i,pcs[b][i]);}
