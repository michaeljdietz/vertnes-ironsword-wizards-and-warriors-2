#include "h.h"
uint8_t SN[2048];int SNok;static void xhook(ww_cpu_t*c){if(c->pc==0xFFDD){memcpy(SN,g_mapper.wram,2048);SNok=1;}}
#define R1(a) k1[(a)-0x8000]
/* model of the game's layout tables: every OAM entry of slots 1..18 must be predicted, and every off-window part must be queued */
int main(int c,char**v){init(v[1]);long oamN=0,oamHit=0,qN=0,qHit=0,want=0,wantHit=0;long fr=0,qmax=0,lag=0;const uint8_t*k1=g_mapper.prg_rom+32768;
 for(int r=0;r<63;r++){if(!start(r))continue;srand(r+7);int hold=0,d=7;for(int i=0;i<600;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%150;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;if(i%70<5)B[0]=1;
  static uint8_t snap[2048];retro_run();uint8_t*w=g_mapper.wram;if(!live()||!(g_vert_ext.ctrl&1))continue;fr++;
  struct{int x,y,t,a,s;}M[400];int n=0;int cx=w[0x53]|w[0x54]<<8,cy=w[0x55]|w[0x56]<<8;
  /* state after the frame: OAM shows positions from the same main-loop pass only if nothing ran since; compare via queue-time snapshot instead */
  extern uint8_t SN[2048];extern int SNok;if(!SNok)continue;w=SN;cx=w[0x53]|w[0x54]<<8;cy=w[0x55]|w[0x56]<<8;
  for(int s=18;s>=0;s--){if(!w[0x2be +s])continue;int dx=(int16_t)((w[0x213+s]|w[0x226+s]<<8)-cx),dy=(int16_t)((w[0x24c+s]|w[0x25f+s]<<8)-cy);if(dx< -64||dx>=320||dy< -160||dy>=352)continue;int seen=dy>=-64&&dy<256;int f=w[0x30a+s];if(f==255)continue;int ex=0;if(!s){dy+=(int8_t)w[0xcc];ex=w[0xf5];}
   int lo,hi;if(s==0){lo=0xa93d;hi=0xaa3c;}else if(s<3){lo=0xb113;hi=0xb142;}else if(s<11){lo=0xaeed;hi=0xafbf;}else{int q=R1(0x8a8c+w[0x42]);if(!q){lo=0xa93d;hi=0xaa3c;}else if(q&0x80){lo=0xacf3;hi=0xadf0;}else{lo=0xab3b;hi=0xac17;}}
   int p=R1(lo+f)|R1(hi+f)<<8;if(p<0x8000)continue;int fl=(w[0x2d1+s]&1)?0x40:0;int cn=R1(p);for(int j=0;j<cn;j++){int ddx=(int8_t)R1(p+1+j*4),ddy=(int8_t)R1(p+2+j*4);if(fl)ddx=(int8_t)-ddx;int X=dx+ddx,Y=dy+ddy;if(X<0||X>255)continue;M[n].x=X;M[n].y=Y;M[n].t=R1(p+3+j*4);M[n].a=(R1(p+4+j*4)^fl)|ex;M[n].s=seen?s:-1;n++;}}
  for(int o=1;o<64;o++){uint8_t*q=g_mapper.oam+o*4;if(q[0]>=246)continue;oamN++;for(int m=0;m<n;m++)if(M[m].x==q[3]&&M[m].y==q[0]&&M[m].t==q[1]){oamHit++;break;}}
  if(g_vert_ext.spr_count>qmax)qmax=g_vert_ext.spr_count;
  for(unsigned o=0;o<g_vert_ext.spr_count;o++){nv_ext_spr_t*q=&g_vert_ext.spr_queue[o];qN++;for(int m=0;m<n;m++)if(M[m].x==q->x&&M[m].y+1==q->y&&M[m].t==q->tile&&M[m].a==q->attr){qHit++;break;}}
  for(int m=0;m<n;m++)if(M[m].s<0||M[m].y<0||M[m].y>=247){want++;for(unsigned o=0;o<g_vert_ext.spr_count;o++){nv_ext_spr_t*q=&g_vert_ext.spr_queue[o];if(M[m].x==q->x&&M[m].y+1==q->y&&M[m].t==q->tile){wantHit++;break;}}}
 }}
 printf("frames %ld | on-screen sprites explained by the model %ld/%ld | queued parts correct %ld/%ld | parts that should be queued and are %ld/%ld | most in one frame %ld\n",fr,oamHit,oamN,qHit,qN,wantHit,want,qmax);}
