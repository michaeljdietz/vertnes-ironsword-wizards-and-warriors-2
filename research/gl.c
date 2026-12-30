#define SUITE_NO_MAIN
#include "map_exact_suite.c"
/* a frame is "scrambled" when, with the screen live, the playfield is drawn with the wrong pattern table */
static int ctrl100;static void h2(void*q,void*x){hook(q,x);}
int main(int c,char**v){setup(v[1]);int only=c>2?strtol(v[2],0,16):-1;int shown=0;for(int r=0;r<63;r++){if(only>=0&&r!=only)continue;if(!start_room(r))continue;uint8_t*w=g_mapper.wram;memset(g_btn,0,16);int pw=(w[0x40]+1)*256,ph=(w[0x41]+1)*256,px=w[0x213]|w[0x226]<<8,py=w[0x24c]|w[0x25f]<<8;int leg[4][2]={{24,24},{pw-24,24},{pw-24,ph-24},{24,ph-24}};int bad=0,first=-1,n=0,fl=0;
 for(int l=0;l<4;l++)for(int i=0;i<4000&&(px!=leg[l][0]||py!=leg[l][1]);i++){for(int q=0;q<3;q++){px+=(px<leg[l][0])-(px>leg[l][0]);py+=(py<leg[l][1])-(py>leg[l][1]);}if(w[0x42]!=r)goto nx;put_player(px,py);int L=live();retro_run();n++;
   /* top-left text of the HUD must sit at native lines 192+; count its pixels */
   int hud=0;for(int y=180;y<240;y++)for(int x=0;x<40;x++)hud+=(g_native_fb[y*256+x]&0xffffff)==0xC0DFFF||(g_native_fb[y*256+x]&0xffffff)==0xD3D2FF;
   if(L&&live()&&hud<100){bad++;if(first<0){first=n;fl=l;}}}
 nx:if(bad)printf("%02X: %d/%d frames without a proper HUD, first at %d (leg %d, player %d,%d) vec %02X%02X f0=%02X 58=%02X 64=%02X\n",r,bad,n,first,fl,px,py,w[0x453],w[0x452],w[0xf0],w[0x58],w[0x64]);if(only>=0){FILE*f=fopen(v[3],"wb");fprintf(f,"P6\n256 240\n255\n");for(int i=0;i<256*240;i++){uint32_t t=g_native_fb[i];fputc(t>>16,f);fputc(t>>8,f);fputc(t,f);}fclose(f);}}}
