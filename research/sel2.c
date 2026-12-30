#include "playthrough_driver.h"
int main(int c,char**v){setup(v[1]);verbose=0;int bt[]={0,8,2,3,4,5,6,7};const char*nm[]={"B","A","Select","Start","Up","Down","Left","Right"};
 for(int k=0;k<8;k++){start_room(0x13);W=g_mapper.wram;W[0x454]=W[0x456]=W[0x457]=3;idle(120,-1);idle(4,2);idle(100,-1);if(k==0)ppmv("sp_0");uint32_t s0=0;for(int q=0;q<256*344;q++)s0=s0*31+g_fb[q];int on=!live();memset(g_btn,0,16);for(int i=0;i<150;i++){memset(g_btn,0,16);if(i<4)g_btn[bt[k]]=1;retro_run();}uint32_t s1=0;for(int q=0;q<256*344;q++)s1=s1*31+g_fb[q];printf("%s: screen open %d -> %s\n",nm[k],on,live()?"back in the game":s0!=s1?"screen changed":"nothing");}
 /* Select held and Up: flips the view? */
 start_room(0x13);idle(60,-1);memset(g_btn,0,16);g_btn[2]=g_btn[4]=1;retro_run();printf("Select+Up flips: %d\n",g_vert_ext.user_force_native);
 /* title: Start leads to? */
}
