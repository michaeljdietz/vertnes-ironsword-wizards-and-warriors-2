#define SUITE_NO_MAIN
#include "map_exact_suite.c"
static uint64_t nmi,inj,ti;static int in,fr;static int first=1;static long hist[8];static uint8_t prevr[2048];
static void h2(void*q,void*x){ww_cpu_t*c=q;hook(q,x);int I=g_mapper.active_bank>=8;if(I&&!in){in=1;ti=c->cycles;}if(!I&&in){in=0;inj+=c->cycles-ti;static long mx;if(inj>mx){mx=inj;if(mx>60000)printf("  f%d injected %ld\n",fr,mx);}}
 if(c->pc==0xFFDD){nmi=c->cycles;inj=0;}
 if(c->pc==0x8C01&&g_mapper.active_bank==1&&first){first=0;if(g_ppu.status&0x40){hist[0]++;if(hist[0]<4)printf("  frame %d: split poll with OLD flag, %ld cycles after NMI (minus injected), oam0 y %d, $0700 %d a %02X $64=%02X vbl %d room %02X\n",fr,(long)(c->cycles-nmi-inj),g_mapper.oam[0],g_mapper.wram[0x700],g_mapper.oam[2],g_mapper.wram[0x64],g_ppu.status>>7,g_mapper.wram[0x42]);}else hist[1]++;}
 if(c->pc==0xFFDD)first=1;}
int main(int c,char**v){setup(v[1]);int r=strtol(v[2],0,16);start_room(r);g_cpu.pc_hook=h2;uint8_t*w=g_mapper.wram;memset(g_btn,0,16);int pw=(w[0x40]+1)*256,ph=(w[0x41]+1)*256,px=w[0x213]|w[0x226]<<8,py=w[0x24c]|w[0x25f]<<8;int leg[4][2]={{24,24},{pw-24,24},{pw-24,ph-24},{24,ph-24}};
 for(int l=0;l<4;l++)for(int i=0;i<4000&&(px!=leg[l][0]||py!=leg[l][1]);i++){for(int q=0;q<3;q++){px+=(px<leg[l][0])-(px>leg[l][0]);py+=(py<leg[l][1])-(py>leg[l][1]);}if(w[0x42]!=r)goto nx;put_player(px,py);static int np;long h1=hist[1];retro_run();fr++;if(hist[1]==h1&&np<4){np++;printf("  f%d no split: pc %04X bank %d sp %02X vec %02X%02X turbo %d entities:",fr,g_cpu.pc,g_mapper.active_bank,g_cpu.sp,w[0x453],w[0x452],g_vert_ext.turbo);for(int z=0;z<19;z++)printf(" %02X/%02X",w[0x2be +z],w[0x30a+z]);printf("\n");}}nx:printf("%s %02X: frames %d old-flag polls %ld, normal %ld\n",v[1],r,fr,hist[0],hist[1]);}
