#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
static int tile(int X,int Y){uint8_t*w=g_mapper.wram;const uint8_t*k=g_mapper.prg_rom+5*32768-32768;
#define P(z) (w[z]|w[z+1]<<8)
#define R(a) k[(a)&0xffff]
 int H=w[0x41]+1,W=w[0x40]+1;if(Y<0||Y>=H*256||X<0||X>=W*256)return -1;int pg=R(P(0x31)+(Y>>8)*W+(X>>8));int pp=R(P(0x33)+pg*2)|R(P(0x33)+pg*2+1)<<8;int m=R(pp+((Y>>5)&7)*8+((X>>5)&7));int mp=R(P(0x35)+m*2)|R(P(0x35)+m*2+1)<<8;return R(mp+((Y>>3)&3)*4+((X>>3)&3));}
int main(int c,char**v){init(v[1]);
 for(int r=0;r<63;r++){if(!start(r))continue;srand(r);long n=0,bad=0;int ymin=99999,ymax=-1,ex=0;int hold=0,d=7,r42=g_mapper.wram[0x42];int ph=0;int W=g_mapper.wram[0x40]+1,H=g_mapper.wram[0x41]+1;
  for(int i=0;i<2500;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%150;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;if(i%70<5)B[0]=1;if(rand()%300<4)B[4]=1;retro_run();
   uint8_t*w=g_mapper.wram;if(!live()||w[0x42]!=r42)break;int cy=w[0x55]|w[0x56]<<8,cx=w[0x53]|w[0x54]<<8;if(cy<ymin)ymin=cy;if(cy>ymax)ymax=cy;
   if((cx&255)!=0&&0)continue;
   for(int ty=1;ty<21;ty++)for(int tx=1;tx<31;tx++){int X=(cx&~7)+tx*8,Y=(cy&~7)+ty*8;int row=((w[3]>>3)+ty)%30,col=((w[2]>>3)+tx)&31;int t=tile(X,Y);n++;if(t!=g_mapper.ciram[row*32+col]){bad++;if(!ex){ex=1;printf("   first diff f%d ty%d tx%d map=%02X nt=%02X cam %d,%d s=%02X,%02X\n",i,ty,tx,t,g_mapper.ciram[row*32+col],cx,cy,w[2],w[3]);}}}
  }
  printf("%02X r42=%02X pages %dx%d camY %d..%d (max %d) mism %ld/%ld cc=%02X ef=%02X 46=%02X\n",r,r42,W,H,ymin,ymax,(H-1)*256+64,bad,n,g_mapper.wram[0xcc],g_mapper.wram[0xef],g_mapper.wram[0x46]);}
}
