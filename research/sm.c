#include "playthrough_driver.h"
static int vert;
static void st(void){if(live())put_player(px,py);memset(g_btn,0,16);if(vert)step1();else{W=g_mapper.wram;W[0x6a]=0xff;retro_run();fr_++;}}
int main(int c,char**v){setup(v[1]);vert=c>2;verbose=0;start_room(0x3b);W=g_mapper.wram;for(int i=0;i<60;i++)st(),cur();cur();
 for(int i=0;i<900;i++){int cy=rd16(W,0x55),cx=rd16(W,0x53);int tx=624,ty=700;for(int k=0;k<4;k++){int nx=px+(px<tx)-(px>tx),ny=py+(py<ty)-(py>ty);if(nx-cx>200&&cx<0x400)nx=px;if(ny-cy<50&&cy>0&&ny<py)ny=py;px=nx;py=ny;}st();if(i%90==0)printf("%d: pl %d,%d (ram %d,%d) cam %d,%d C6 %02X live %d st %02X\n",i,px,py,W[0x213]|W[0x226]<<8,W[0x24c]|W[0x25f]<<8,rd16(W,0x53),rd16(W,0x55),W[0xc6],live(),W[0x2be]);}
 FILE*f=fopen(vert?"out/sm_v.ppm":"out/sm_o.ppm","wb");fprintf(f,"P6\n256 %d\n255\n",344);for(int i=0;i<256*344;i++){uint32_t t=g_fb[i];fputc(t>>16,f);fputc(t>>8,f);fputc(t,f);}fclose(f);}
