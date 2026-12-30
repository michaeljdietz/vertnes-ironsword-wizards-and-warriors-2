#include "h.h"
static uint64_t lastc,mx;static int inj;static uint64_t t0;static long nr;static uint64_t tot;
static void xhook(ww_cpu_t*c){if(g_mapper.active_bank>=8&&!inj){inj=1;t0=c->cycles;}else if(g_mapper.active_bank<8&&inj){inj=0;uint64_t d=c->cycles-t0;tot+=d;nr++;if(d>mx)mx=d;}}
#define P(z) (w[z]|w[z+1]<<8)
#define R(a) k[(a)&0xffff]
static int xs[64][64];
static int extid(int r,int ab){switch(r){case 4:return 0x15;case 5:case 6:case 7:case 0xb:case 0xd:case 0xe:return 0xf;case 0x10:return ab==0x3e?0:0xf;case 0x15:case 0x16:return ab==0x19?0x1b:ab==0x1d?0x1f:0xf;case 0x19:return 2;case 0x1a:return 0x37;case 0x1b:return 0xf;case 0x24:case 0x25:case 0x27:case 0x29:return 1;case 0x3e:return 0;default:return 0x1c;}}
static int tile(int X,int Y){uint8_t*w=g_mapper.wram;const uint8_t*k=g_mapper.prg_rom+4*32768;int W=w[0x40]+1,H=w[0x41]+1;int ex=0;if(X<0||X>=W*256||Y<0)return -1;if(Y>=H*256){if(H>1||Y>=H*256+24)return -1;ex=1;}
 int y=ex?255:Y;int pg=R(P(0x31)+(y>>8)*W+(X>>8));int pp=R(P(0x33)+pg*2)|R(P(0x33)+pg*2+1)<<8;int m=R(pp+((y>>5)&7)*8+((X>>5)&7));if(ex)m=extid(w[0x42],m);int mp=R(P(0x35)+m*2)|R(P(0x35)+m*2+1)<<8;int tr=(Y>>3)&3;if(ex&&w[0x42]==0x3e)tr=3;return R(mp+tr*4+((X>>3)&3));}
static long HY[600];static long blk;static uint32_t E1[256*280];
int main(int c,char**v){int frames=atoi(v[2]);init(v[1]);long TF=0,TB=0,TL=0,badrooms=0;
 for(int r=0x2b;r<0x2d;r++){if(!start(r))continue;srand(r+100);int hold=0,d=7,r42=g_mapper.wram[0x42];long f=0,bad=0,badf=0,left=0,off=0;int shown=0,pmin=999,pmax=-1;
  for(int i=0;i<frames;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%150;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;if(i%70<5)B[0]=1;if(rand()%250<6)B[4]=1;if(rand()%700==0)B[3]=1;
   uint8_t*w=g_mapper.wram;if(!live()){retro_run();continue;}if(w[0x42]!=r42){r42=w[0x42];}
   int on=g_vert_ext.ctrl&1;int cy=P(0x55),cx=P(0x53),H=w[0x41]+1;int T=cy-60;int mxT=H==1?0:H*256-280;if(T<0)T=0;if(T>mxT)T=mxT;int pad=cy-T;
   if(!on||g_vert_ext.pad_top!=pad)off++; if(pad<pmin)pmin=pad;if(pad>pmax)pmax=pad;
   int room=w[0x42];uint32_t pal[16];for(int q=0;q<16;q++)pal[q]=ww_ppu_nes_color(g_ppu.palette[(q&3)?q:0]);
   for(int y=0;y<280;y++){int Y=T+y;for(int x=0;x<256;x++){int X=cx+x;if(getenv("OLDCORE")&&(x+0)<8-(cx&7)&&(cx&7))X+=256;int t=tile(X,Y);int p=0;if(room==0x3e)p=-1;if(room==0x21){p=1;int nr=((Y-64)>>3),nc=X>>3;if(nr>=12&&nr<20&&nc>=20&&nc<32)p=0;}
     if(p<0){int nr=(Y-64)>>3;if(nr<4)p=2;else if(nr>=22)p=1;else{int a=g_mapper.ciram[0x3c0+(nr>>2)*8+(X>>5)];p=a>>(((nr&2)?4:0)+((X>>3&2)?2:0))&3;}}
     if(t<0){E1[y*256+x]=0xFFFFFFFF;continue;}int a=0x1000+t*16+(Y&7),b7=7-(X&7);int cc=(g_mapper.chr_ram[a]>>b7&1)|(g_mapper.chr_ram[a+8]>>b7&1)<<1;E1[y*256+x]=pal[cc?p*4+cc:0];}}
   for(int s=1;s<64;s++)g_mapper.oam[s*4]=0xFF;g_vert_ext.spr_count=0;uint8_t ch=0;
   retro_run();f++;int fb=0;long lf=0;
   for(int y=0;y<280;y++)for(int x=0;x<256;x++){if((g_fb[y*256+x]^E1[y*256+x])&0xffffff){if(x<8){left++;lf++;}else{HY[y-pad+100]++;fb++;if(i>100&&shown<60&&(i%7==0)){shown++;printf("   %02X f%d y%d x%d got %06X want %08X cam %d,%d T%d pad%d\n",r,i,y,x,g_fb[y*256+x],E1[y*256+x],cx,cy,T,pad);}}}}
   {int uni=1;for(int q=1;q<256*276&&uni;q++)uni=g_fb[q]==g_fb[0];if(uni){static int nb;fb=0;left-=lf;blk++;}}bad+=fb;badf+=fb>0;if(fb>0&&getenv("P")){static int np;char q[99];if(np<3){sprintf(q,"out/bad_%02d.ppm",np);ppm(q,g_fb,256,344);sprintf(q,"out/want_%02d.ppm",np);ppm(q,E1,256,280);np++;}}if(fb>0&&getenv("V")){int a=999,b=-1;for(int y=0;y<280;y++)for(int x=8;x<256;x++)if((g_fb[y*256+x]^E1[y*256+x])&0xffffff){if(y<a)a=y;if(y>b)b=y;}printf("  %02X>%02X f%d px %d lines %d..%d cam %d,%d T%d pad %d live %d on %d bright %02X\n",r42,g_mapper.wram[0x42],i,fb,a,b,cx,cy,T,pad,live(),g_vert_ext.ctrl,g_ppu.mask);}}
  TF+=f;TB+=bad;TL+=left;if(bad||left||off){badrooms++;printf("%02X frames %ld badframes %ld badpx %ld leftcol %ld setup-off %ld pad %d..%d\n",r,f,badf,bad,left,off,pmin,pmax);}}
 for(int y=0;y<600;y++)if(HY[y])printf("native line %d: %ld\n",y-100,HY[y]);
 printf("blackout frames skipped %ld\n",blk);printf("TOTAL frames %ld bad px %ld left-col px %ld rooms with any %ld | injected cycles avg %ld max %ld\n",TF,TB,TL,badrooms,(long)(tot/(nr?nr:1)),(long)mx);}
