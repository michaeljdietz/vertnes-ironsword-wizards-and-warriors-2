#define SUITE_NO_MAIN
#include "map_exact_suite.c"
static long cnt[65536][2];static int val[65536],last[65536];static int fr,R;
static void h2(void*q,void*x){ww_cpu_t*c=q;hook(q,x);static int pb;static uint16_t ppc;static int pv;
 uint8_t*w=g_mapper.wram;uint8_t op=c->pc<0x800?w[c->pc]:c->pc>=0x8000?ww_axrom_read_prg(&g_mapper,c->pc):0;int lo=c->pc<0x800?w[(c->pc+1)&2047]:ww_axrom_read_prg(&g_mapper,c->pc+1),hi=c->pc<0x800?w[(c->pc+2)&2047]:ww_axrom_read_prg(&g_mapper,c->pc+2);int a=lo|hi<<8;
 int isw=0,v=0;if((op==0x8d||op==0x9d||op==0x99)&&a>=0x8000){isw=1;v=c->a;}else if(op==0x8e&&a>=0x8000){isw=1;v=c->x;}else if(op==0x8c&&a>=0x8000){isw=1;v=c->y;}else if(op==0x91){int p=w[lo]|w[(uint8_t)(lo+1)]<<8;if(p+c->y>=0x8000){isw=1;v=c->a;}}else if((op==0x9d||op==0x99||op==0xee||op==0xce||op==0xfe||op==0xde||op==0x0e||op==0x4e)&&a>=0x7f00){isw=1;v=-1;}
 if(isw&&(v&8)){int k=c->pc;if(!cnt[k][0])printf("bank%d:$%04X op %02X writes %02X (room %02X)\n",g_mapper.active_bank,k,op,v,w[0x42]);cnt[k][0]++;}}
int main(int c,char**v){setup(v[1]);for(R=0;R<63;R++){start_room(R);g_cpu.pc_hook=h2;uint8_t*w=g_mapper.wram;memset(g_btn,0,16);int pw=(w[0x40]+1)*256,ph=(w[0x41]+1)*256,px=w[0x213]|w[0x226]<<8,py=w[0x24c]|w[0x25f]<<8;int leg[4][2]={{24,24},{pw-24,24},{pw-24,ph-24},{24,ph-24}};
 for(int l=0;l<4;l++)for(int i=0;i<4000&&(px!=leg[l][0]||py!=leg[l][1]);i++){for(int q=0;q<3;q++){px+=(px<leg[l][0])-(px>leg[l][0]);py+=(py<leg[l][1])-(py>leg[l][1]);}if(w[0x42]!=R)goto nx;put_player(px,py);retro_run();fr++;}nx:;}
 for(int k=0;k<65536;k++)if(cnt[k][0])printf("$%04X: %ld times\n",k,cnt[k][0]);}
