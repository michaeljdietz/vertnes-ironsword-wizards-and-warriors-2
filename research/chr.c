#include "h.h"
static void xhook(ww_cpu_t*c){(void)c;}
int main(int c,char**v){init(v[1]);uint8_t done[64]={0};for(int r=0;r<63;r++){if(!start(r))continue;int q=g_mapper.wram[0x42];if(done[q])continue;done[q]=1;char p[99];sprintf(p,"gfx/%02X.bin",q);FILE*f=fopen(p,"wb");fwrite(g_mapper.chr_ram,1,8192,f);for(int i=0;i<32;i++){uint32_t k=ww_ppu_nes_color(g_ppu.palette[i]);fputc(k>>16,f);fputc(k>>8,f);fputc(k,f);}fputc(g_mapper.wram[0],f);fputc(g_mapper.wram[1],f);fwrite(g_mapper.ciram+0x3c0,1,64,f);fclose(f);printf("%02X:%02X,%02X ",q,g_mapper.wram[0],g_mapper.wram[1]);}}
