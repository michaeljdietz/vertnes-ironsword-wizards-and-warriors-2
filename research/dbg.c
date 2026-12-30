#define SUITE_NO_MAIN
#include "map_exact_suite.c"
int main(int c,char**v){setup(v[1]);for(int k=2;k<c;k++){int r=strtol(v[k],0,16);start_room(r);uint8_t*w=g_mapper.wram;memset(g_btn,0,16);int pw=(w[0x40]+1)*256,ph=(w[0x41]+1)*256,px=w[0x213]|w[0x226]<<8,py=w[0x24c]|w[0x25f]<<8;int leg[5][2]={{px,24},{24,24},{pw-24,24},{pw-24,ph-24},{24,ph-24}};int n=0,pb=0;
 for(int l=0;l<5;l++)for(int i=0;i<4000&&(px!=leg[l][0]||py!=leg[l][1]);i++){for(int q=0;q<3;q++){px+=(px<leg[l][0])-(px>leg[l][0]);py+=(py<leg[l][1])-(py>leg[l][1]);}
  if(w[0x42]!=r){printf("%02X left to %02X leg %d\n",r,w[0x42],l);goto nx;}put_player(px,py);int cx=rd16(w,0x53),cy=rd16(w,0x55);long own=own_bad;long b=check_frame();int bad=b||own_bad>own+50;if(bad!=pb){n++;if(n<9)printf("%02X leg%d i%d %s ext %ld own %ld cam %d,%d->%d,%d scroll %02X,%02X player %d,%d\n",r,l,i,bad?"BAD":"ok",b,own_bad-own,cx,cy,rd16(w,0x53),rd16(w,0x55),w[2],w[3],px,py);}pb=bad;}
 nx:;}}
