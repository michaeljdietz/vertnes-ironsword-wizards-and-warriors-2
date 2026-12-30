#include "h.h"
/* original ROM twice; second run gets random garbage in $05-$18 at every live-play NMI */
static int P,lo=5,hi=0x18;static uint32_t s=1;static int cur=-1;
static void xhook(ww_cpu_t*c){if(P&&c->pc==0xFFDD&&live()){for(int a=lo;a<=hi;a++){s=s*1103515245u+12345u;g_mapper.wram[a]=s>>16;}}}
int main(int c,char**v){int fr=atoi(v[2]);static uint8_t A[3000][2048];init(v[1]);if(c>4){lo=strtol(v[3],0,16);hi=strtol(v[4],0,16);}long tot=0,same=0;static long ad[2048];for(int r=0;r<63;r++){for(P=0;P<2;P++){start(r);srand(r+3);int hold=0,d=7;for(int i=0;i<fr;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%150;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;if(i%70<5)B[0]=1;if(rand()%700==0)B[3]=1;if(rand()%250<6)B[4]=1;retro_run();uint8_t*w=g_mapper.wram;if(!P)memcpy(A[i],w,2048);else{int df=0;for(int a=0;a<2048;a++){if(a>=lo&&a<=hi)continue;if(a>=0x100&&a<0x200)continue;if(A[i][a]!=w[a]){df=1;ad[a]++;}}tot++;same+=!df;}}}}
 printf("poison %02X-%02X: identical %ld/%ld;",lo,hi,same,tot);for(int a=0;a<2048;a++)if(ad[a]>0){static int n;if(n++<14)printf(" $%03X:%ld",a,ad[a]);}printf("\n");}
