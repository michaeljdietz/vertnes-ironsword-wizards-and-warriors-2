#define SUITE_NO_MAIN
#include "map_exact_suite.c"
/* life: zero-page/RAM bytes that only go down during random play and are near 0 when the room restarts */
int main(int c,char**v){setup(v[1]);int rs[]={0x20,0x11,0x02,0x28,0x39};static int ok[2048],dn[2048];for(int a=0;a<2048;a++)ok[a]=1;for(int z=0;z<5;z++){start_room(rs[z]);uint8_t p[2048];for(int k=0;k<60;k++)retro_run();memcpy(p,g_mapper.wram,2048);srand(z);int hold=0,d=7;for(int i=0;i<1500;i++){memset(g_btn,0,16);if(hold--<=0){hold=30+rand()%100;d=rand()%2?7:6;}g_btn[d]=1;if(i%50<25)g_btn[8]=1;retro_run();uint8_t*w=g_mapper.wram;if(!live()||w[0x42]!=rs[z])break;for(int a=0;a<2048;a++){if(w[a]>p[a])ok[a]=0;if(w[a]<p[a])dn[a]++;p[a]=w[a];}}}
 for(int a=0;a<2048;a++)if(ok[a]&&dn[a]>4)printf("$%03X drops %d now %d\n",a,dn[a],g_mapper.wram[a]);}
