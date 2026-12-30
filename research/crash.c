#define SUITE_NO_MAIN
#include "map_exact_suite.c"
typedef struct{uint16_t pc;uint8_t b,a,x,y,sp;}T;static T t[1<<16];static unsigned tn;static int dead;
static void h2(void*q,void*x){ww_cpu_t*c=q;hook(q,x);if(dead)return;T*e=&t[tn++&65535];e->pc=c->pc;e->b=g_mapper.active_bank;e->a=c->a;e->x=c->x;e->y=c->y;e->sp=c->sp;
 if(g_mapper.active_bank>9||(c->pc<0x8000&&c->pc!=0x3fc&&!(c->pc>=0x39b&&c->pc<0x415)&&!(c->pc>=0x100&&c->pc<0x800))||c->pc<0x100){dead=1;}}
int main(int c,char**v){setup(v[1]);int r=strtol(v[2],0,16);start_room(r);g_cpu.pc_hook=h2;uint8_t*w=g_mapper.wram;memset(g_btn,0,16);int pw=(w[0x40]+1)*256,ph=(w[0x41]+1)*256,px=w[0x213]|w[0x226]<<8,py=w[0x24c]|w[0x25f]<<8;int leg[4][2]={{24,24},{pw-24,24},{pw-24,ph-24},{24,ph-24}};int fr=0;
 for(int l=0;l<4&&!dead;l++)for(int i=0;i<4000&&!dead&&(px!=leg[l][0]||py!=leg[l][1]);i++){for(int q=0;q<3;q++){px+=(px<leg[l][0])-(px>leg[l][0]);py+=(py<leg[l][1])-(py>leg[l][1]);}if(w[0x42]!=r)break;put_player(px,py);retro_run();fr++;}
 printf("room %02X dead %d frame %d\n",r,dead,fr);if(!dead)return 0;
 /* collapse the trail: print only non sequential jumps, last 40 */
 unsigned n=tn;int out=0;static char L[4000][80];int m=0;for(unsigned i=n-3000;i<n;i++){T*e=&t[i&65535],*p=&t[(i-1)&65535];int d=e->pc-p->pc;if(d<0||d>3||e->b!=p->b){sprintf(L[m++],"%d:%04X>%d:%04X a%02X x%02X y%02X sp%02X",p->b,p->pc,e->b,e->pc,e->a,e->x,e->y,e->sp);}}
 for(int i=m>45?m-45:0;i<m;i++)printf("%s%s",L[i],(i%3==0)?"\n":" | ");printf("\n");}
