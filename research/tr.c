#include "h.h"
/* trace: PCs that write nametable during live play, and ROM data reads */
static unsigned cnt[8][32768]; static unsigned rd[8][32768]; static int on;
static void xhook(ww_cpu_t*c){ if(!on)return; uint8_t bk=g_mapper.active_bank&7; uint8_t op=ww_axrom_read_prg(&g_mapper,c->pc);
 if(c->pc<0x8000)return;
 uint16_t a=ww_axrom_read_prg(&g_mapper,c->pc+1)|ww_axrom_read_prg(&g_mapper,c->pc+2)<<8;
 if((op==0x8D||op==0x8E||op==0x8C)&&a==0x2007){uint16_t v=g_ppu.vram_addr&0x3fff;if(v>=0x2000&&v<0x3F00)cnt[bk][c->pc-0x8000]++;}
 uint16_t ea=0; uint8_t z=a; uint8_t*w=g_mapper.wram;
 if(op==0xB1)ea=(w[z]|w[(uint8_t)(z+1)]<<8)+c->y; else if(op==0xBD||op==0xBC)ea=a+c->x; else if(op==0xB9||op==0xBE)ea=a+c->y; else if(op==0xA1)ea=w[(uint8_t)(z+c->x)]|w[(uint8_t)(z+c->x+1)]<<8;
 if(ea>=0x8000)rd[bk][ea-0x8000]++; }
int main(int c,char**v){init(v[1]);int r=strtol(v[2],0,16);on=0;
 if(c>4)on=1; int ok=start(r);on=1;printf("live %d\n",ok);
 for(int i=0;i<900;i++){memset(B,0,16);B[(i/220)%2?6:7]=1;if(i%50<25)B[8]=1;if(live()==0&&0)break;retro_run();}
 for(int b=0;b<8;b++)for(int i=0;i<32768;i++)if(cnt[b][i])printf("NT write B%d:$%04X x%u\n",b,0x8000+i,cnt[b][i]);
 for(int b=0;b<8;b++){int s=-1;unsigned n=0;for(int i=0;i<=32768;i++){int q=i<32768&&rd[b][i];int near=0;for(int k=0;k<12&&i+k<32768;k++)near|=rd[b][i+k]!=0;if(q){if(s<0)s=i;n+=rd[b][i];}if(!near&&s>=0){printf("ROM read B%d:$%04X-$%04X %u\n",b,0x8000+s,0x8000+i-1,n);s=-1;n=0;}}}
 printf("sx=%02X sy=%02X\n",g_mapper.wram[2],g_mapper.wram[3]);}
