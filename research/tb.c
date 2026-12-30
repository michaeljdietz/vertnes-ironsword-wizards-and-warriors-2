#include "playthrough_driver.h"
int main(int c,char**v){setup(v[1]);verbose=0;cheat=1;int R[]={0x00,0x02,0x03,0x07,0x0A,0x0F,0x11,0x12,0x13,0x18,0x1C,0x1D,0x1F,0x20,0x22,0x26,0x28,0x2A,0x2D,0x2E,0x34,0x37,0x39,0x3C};
 for(int k=0;k<24;k++)for(int b=0;b<2;b++){int r=R[k];if(!start_room(r))continue;W=g_mapper.wram;lastroom=r;idle(30,-1);cur();int H=(W[0x41]+1)*256,mx=W[0x40]*256;int tx=px,ty=b?H-40:30,ok=0;
  for(int i=0;i<1600&&W[0x42]==r;i++){int cy=rd16(W,0x55),my=W[0x41]*256+72;if((b&&cy>=my-8)||(!b&&cy<=8)){ok=1;break;}for(int q=0;q<4;q++){int ny=py+(py<ty)-(py>ty);if(ny>py&&ny-cy>140)ny=py;if(ny<py&&ny-cy<50)ny=py;py=ny;}if(live())put_player(px,py);memset(g_btn,0,16);step1();}
  char n[30];sprintf(n,"%s_%02X",b?"bot":"top",r);if(W[0x42]==r)ppmv(n);if(!ok)printf("%s cam %d of %d room %02X; ",n,rd16(W,0x55),(H-256)+72,W[0x42]);}
 printf("\nadded-area wrong %ld, own px %ld, frames %ld\n",ext_bad,own_bad,tf);}
