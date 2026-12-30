#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libretro_core.c"
static uint8_t B[16];static int room=-1,warped;
static bool env(unsigned c,void*d){(void)c;(void)d;return false;}
static void vid(const void*d,unsigned w,unsigned h,size_t p){(void)d;(void)w;(void)h;(void)p;}
static size_t ab(const int16_t*d,size_t f){(void)d;return f;}static void ip(void){}
static int16_t is(unsigned p,unsigned d,unsigned i,unsigned id){(void)d;(void)i;return p==0&&id<16?B[id]:0;}
static void xhook(ww_cpu_t*c);
static void hook(void*q,void*x){(void)x;ww_cpu_t*c=q;if(room>=0&&!warped&&g_mapper.active_bank==0&&c->pc==0x828A){c->a=room;warped=1;}xhook(c);}
static uint8_t RB[600000];static size_t RZ;
static void init(const char*p){FILE*f=fopen(p,"rb");RZ=fread(RB,1,sizeof RB,f);fclose(f);retro_set_environment(env);retro_set_video_refresh(vid);retro_set_audio_sample_batch(ab);retro_set_input_poll(ip);retro_set_input_state(is);retro_init();}
static int live(void){return g_mapper.wram[0x452]==0x66&&g_mapper.wram[0x453]==0xBA&&g_mapper.wram[0x700]==175;}
static int start(int r){struct retro_game_info g={0};g.data=RB;g.size=RZ;retro_load_game(&g);g_cpu.pc_hook=hook;room=r;warped=0;memset(B,0,16);
 for(int i=0;i<1500;i++){memset(B,0,16);if(i>=450&&i<600&&i%60<4)B[3]=1;retro_run();if(warped&&live()&&i>650){memset(B,0,16);for(int k=0;k<30;k++)retro_run();return live();}}return 0;}
static void ppm(const char*p,const uint32_t*fb,int w,int h){FILE*f=fopen(p,"wb");fprintf(f,"P6\n%d %d\n255\n",w,h);for(int i=0;i<w*h;i++){uint8_t r[3]={fb[i]>>16,fb[i]>>8,fb[i]};fwrite(r,1,3,f);}fclose(f);}
