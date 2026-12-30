#define SUITE_NO_MAIN
#include "map_exact_suite.c"
/* stale tiles in the game's own tile map, same forced movement, any ROM */
static int stale(void){uint8_t*w=g_mapper.wram;int cx=rd16(w,0x53),cy=rd16(w,0x55),n=0;for(int ty=1;ty<21;ty++)for(int tx=1;tx<31;tx++){int row=((w[3]>>3)+ty)%30,col=((w[2]>>3)+tx)&31;int t=map_tile(w,(cx&~7)+tx*8,(cy&~7)+ty*8);if(t>=0&&t!=g_mapper.ciram[row*32+col])n++;}return n;}
int main(int c,char**v){int sp=atoi(v[2]);setup(v[1]);long tot=0,fr=0;int rooms=0;for(int r=0;r<63;r++){if(!start_room(r))continue;uint8_t*w=g_mapper.wram;memset(g_btn,0,16);int pw=(w[0x40]+1)*256,ph=(w[0x41]+1)*256,px=w[0x213]|w[0x226]<<8,py=w[0x24c]|w[0x25f]<<8;int leg[5][2]={{px,24},{24,24},{pw-24,24},{pw-24,ph-24},{24,ph-24}};long b=0;
 for(int l=0;l<5;l++)for(int i=0;i<4000&&(px!=leg[l][0]||py!=leg[l][1]);i++){for(int q=0;q<sp;q++){px+=(px<leg[l][0])-(px>leg[l][0]);py+=(py<leg[l][1])-(py>leg[l][1]);}if(w[0x42]!=r)goto nx;put_player(px,py);retro_run();fr++;if(live())b+=stale()>0;}
 nx:tot+=b;if(b)rooms++;}printf("%s speed %d: frames with stale own tiles %ld/%ld in %d rooms\n",v[1],sp,tot,fr,rooms);}
