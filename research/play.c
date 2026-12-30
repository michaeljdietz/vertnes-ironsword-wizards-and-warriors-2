#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
/* play a bit, press start (pause), capture; also title */
int main(int c,char**v){init(v[1]);struct retro_game_info g={0};g.data=RB;g.size=RZ;retro_load_game(&g);g_cpu.pc_hook=hook;room=-1;for(int i=0;i<300;i++)retro_run();ppm("out/p_00.ppm",g_fb,256,344);
 int rs[]={0x02,0x39,0x20,0x28,0x10};int k=1;for(int z=0;z<5;z++){start(rs[z]);srand(5+z);for(int i=0;i<200+z*40;i++){memset(B,0,16);B[7]=1;if(i%50<25)B[8]=1;if(i%60<8)B[0]=1;retro_run();}char p[99];sprintf(p,"out/p_%02d.ppm",k++);ppm(p,g_fb,256,344);if(z==1){memset(B,0,16);retro_run();B[3]=1;for(int i=0;i<5;i++)retro_run();memset(B,0,16);for(int i=0;i<30;i++)retro_run();ppm("out/p_09.ppm",g_fb,256,344);printf("pause vec %02X%02X ctrl %02X\n",g_mapper.wram[0x453],g_mapper.wram[0x452],g_vert_ext.ctrl);}}}
