#include "h.h"
static int zero;static uint64_t last;static int was;
static void xhook(ww_cpu_t*c){int in=g_mapper.active_bank>=8||(g_mapper.active_bank==0&&((c->pc>=0xFF54&&c->pc<0xFF80)||c->pc==0xFFE3));if(zero&&was){c->cycles=last;}last=c->cycles;was=in;}
int main(int c,char**v){static uint8_t A[1500][2048];static uint8_t LV[1500];zero=c>4;int fr=atoi(v[3]);static uint8_t ro[2][600000];size_t z[2];for(int k=0;k<2;k++){FILE*f=fopen(v[1+k],"rb");z[k]=fread(ro[k],1,600000,f);}
 init(v[1]);long same=0,tot=0;static long ad[2048];int rb=0;for(int r=0;r<63;r++){if(c>5&&!strchr(v[5],0)){}if(c>5){char q[4];sprintf(q,"%02X",r);if(!strstr(v[5],q))continue;}long first=-1;for(int k=0;k<2;k++){memcpy(RB,ro[k],z[k]);RZ=z[k];was=0;start(r);srand(r+3);int hold=0,d=7;for(int i=0;i<fr;i++){memset(B,0,16);if(hold--<=0){hold=30+rand()%150;d=rand()%2?7:6;}B[d]=1;if(i%50<25)B[8]=1;if(i%70<5)B[0]=1;if(rand()%700==0)B[3]=1;retro_run();uint8_t*w=g_mapper.wram;
   if(!k)memcpy(A[i],w,2048);else{int df=0;for(int a=0;a<2048;a++){if((a>=0x447&&a<=0x45d)||(a>=0x68a&&a<=0x699)||(a>=0x100&&a<0x200)||a==0x702||a==0x703)continue;if(a>=5&&a<=0x18)continue;if(A[i][a]!=w[a]){if(first<0&&!df)printf("\n r%02X f%d:",r,i);if(first<0)printf(" $%03X %02X/%02X",a,A[i][a],w[a]);df=1;ad[a]++;}}tot++;if(!df)same++;else if(first<0)first=i;}}}
  if(first>=0){rb++;printf("%02X@%ld ",r,first);}}
 printf("\nframes identical %ld/%ld, rooms diverging %d; most-differing:",same,tot,rb);for(int q=0;q<12;q++){int b=0;for(int a=1;a<2048;a++)if(ad[a]>ad[b])b=a;if(!ad[b])break;printf(" $%03X:%ld",b,ad[b]);ad[b]=0;}printf("\n");}
