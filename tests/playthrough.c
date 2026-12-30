#include "playthrough_driver.h"
int main(int c,char**v){setup(v[1]);newgame();
 take(362,528,"chest");take(836,368,"chest");
 door(976,968,1);take(40,464,"chest");door(48,40,0);
 take(992,752,"golden item 1");go(416,208,60);waitlive(3000);go(472,225,300);waitlive(4000);idle(400,-1);
 door(992,816,0x0c);take(104,368,"spell 1");door(728,456,2);
 door(65,40,5);take(48,208,"chest");door(472,200,2);door(344,72,3);take(672,528,"chest");door(289,584,2);
 door(919,40,4);
 boss(340,424,200,3000,0xc8);
 take(160,144,"sword piece 1");door(223,200,0x0f);
 take(992,464,"golden item 2");take(144,1104,"chest");take(880,1232,"chest");door(568,1224,0x11);take(176,1744,"chest");ents();
 go(112,968,60);logf_("frog: room %02X F1 %02X\n",W[0x42],W[0xf1]);waitlive(4000);idle(120,-1);logf_("room %02X F1 %02X at %d,%d\n",W[0x42],W[0xf1],W[0x213]|W[0x226]<<8,W[0x24c]|W[0x25f]<<8);
 door(120,1992,0x10);door(96,168,0x1a);take(96,144,"crest 2");door(728,208,0x10);
 go(140,180,0);{int r=W[0x42];for(int i=0;i<300&&W[0x42]==r;i++){if(live())put_player(140,180+i);step1();}}logf_("fell to %02X\n",W[0x42]);waitlive(3000);idle(60,-1);
 take(384,976,"chest");take(1296,432,"chest");ents();ppmv("pt_a");
 go(700,8,0);{int r=W[0x42];for(int i=0;i<200&&W[0x42]==r;i++){if(live()){put_player(700,65536-i%30);W[0x2be]=2;}step1();}}logf_("up to %02X\n",W[0x42]);waitlive(3000);idle(100,-1);ents();
 go(1800,206,0);W[0x2be]=1;idle(30,-1);fight(1826,7,15000,0xc8);ppmv("pt_a");
 for(int i=0;i<2500&&W[0x42]==0x10;i++){cur();if(i%250==0)logf_("   after %d,%d st %02X 70 %02X\n",px,py,W[0x2be],W[0x70]);idle(1,i>400?7:-1);}
 logf_("room %02X\n",W[0x42]);if(W[0x42]==0x10)door(2008,40,0x1b);
 take(160,144,"sword piece 2");door(223,200,0x13);take(176,240,"chest");door(64,40,0x1c);
 take(448,1232,"chest");take(432,912,"chest");door(560,552,0x1f);take(304,712,"golden item 3");door(288,712,0x1c);
 door(400,488,0x21);ents();go(110,200,60);waitlive(4000);idle(200,-1);logf_("dragon: room %02X F1 %02X\n",W[0x42],W[0xf1]);ppmv("pt_a");door(33,200,0x1c);door(464,256,0x20);
 take(112,592,"chest");take(384,1232,"chest");take(432,912,"chest");door(432,456,0x25);take(144,176,"chest");door(472,104,0x20);door(800,1000,0x26);take(272,80,"crest 3");door(472,393,0x20);
 go(830,1360,0);{int P[][3]={{830,1440,7},{860,1440,7},{830,1440,7},{840,1440,7},{830,1440,7},{940,1440,6}};hover(P,6,1200,0xc8);}ents();door(984,1448,0x27);
 take(160,144,"sword piece 3");door(223,200,0x28);
 take(368,576,"golden item 4");take(1136,112,"chest");take(1360,1040,"chest");door(984,904,0x34);take(112,48,"crest 4");door(32,456,0x28);
 door(288,1192,0x29);ents();go(100,110,60);waitlive(4000);idle(200,-1);logf_("bear: room %02X F1 %02X\n",W[0x42],W[0xf1]);ents();ppmv("pt_a");door(32,104,0x2a);
 {int q[][2]={{112,80},{432,80},{688,304},{368,400},{560,848},{208,944},{400,1136},{400,1232},{176,1392}};for(int i=0;i<9;i++)take(q[i][0],q[i][1],"chest");}
 door(216,1480,0x2b);ents();ppmv("pt_b");go(0x177,200,60);logf_("room %02X F0 %02X\n",W[0x42],W[0xf0]);waitlive(3000);idle(60,-1);ents();
 {int P[][3]={{360,170,7},{360,170,7},{360,170,7}};hover(P,3,1500,0xc8);}ents();ppmv("pt_a");for(int i=0;i<1500&&W[0x42]==0x2c;i++)idle(1,-1);waitlive(3000);idle(60,-1);logf_("room %02X\n",W[0x42]);
 if(W[0x42]==0x2c){go(300,200,0);for(int i=0;i<200&&W[0x42]==0x2c;i++){if(live())put_player(300,200+i/2);step1();}logf_("room %02X\n",W[0x42]);waitlive(3000);idle(60,-1);}
 take(144,144,"sword piece 4");door(223,200,0x2d);take(176,1520,"chest");door(144,40,0x39);take(1288,1232,"chest");door(1357,40,0x3a);ents();door(105,8,0x3b);ents();idle(200,-1);logf_("C8 %02X %02X %02X %02X\n",W[0xc8],W[0xc9],W[0xca],W[0xcb]);ppmv("pt_b");
 go(624,740,240);logf_("arena C6 %02X C8 %02X %02X %02X %02X\n",W[0xc6],W[0xc8],W[0xc9],W[0xca],W[0xcb]);ents();ppmv("pt_a");
 for(int i=0;i<40000&&W[0x42]==0x3b&&(W[0xc8]|W[0xc9]|W[0xca]|W[0xcb]);i++){int e=-1;for(int z=11;z<19;z++){int t=W[0x2be + z];if(t>=0x1a&&t<=0x1d){e=z;break;}}
   int x=624,y=740;if(e>=0){x=W[0x213 + e]|W[0x226 + e]<<8;y=W[0x24c + e]|W[0x25f + e]<<8;}int off=(i/600)%2?28:-28;cur();int tx=x+off,ty=y+((i/300)%3-1)*10;if(ty>755)ty=755;if(ty<200)ty=200;if(tx<450)tx=450;if(tx>840)tx=840;
   int cy=rd16(W,0x55),tl=W[0x4e]-8;for(int k=0;k<4;k++){int ny=py+(py<ty)-(py>ty);if(ny<py&&ny-cy<tl)ny=py;px+=(px<tx)-(px>tx);py=ny;}memset(g_btn,0,16);if(live()){put_player(px,py);if(W[0x2be]==2||W[0x2be]==3||W[0x2be]==7)W[0x2be]=1;}
   if(i%30>=28)g_btn[off<0?7:6]=1;if(i%30<26&&i%13<5)g_btn[0]=1;step1();if(i==300)ppmv("pt_b");
   if(i%1500==1499){logf_("  i%d %02X %02X %02X %02X me %d,%d cam %d,%d\n",i,W[0xc8],W[0xc9],W[0xca],W[0xcb],px,py,rd16(W,0x53),rd16(W,0x55));}}
 logf_("heads %02X %02X %02X %02X room %02X f%d\n",W[0xc8],W[0xc9],W[0xca],W[0xcb],W[0x42],fr_);
 for(int i=0;i<9000;i++){if(live()&&W[0x42]==0x3b){int e=-1;for(int z=11;z<19;z++)if(W[0x2be + z]>=0x70)e=z;if(e>=0){int x=W[0x213 + e]|W[0x226 + e]<<8,y=W[0x24c + e]|W[0x25f + e]<<8;cur();int tx=x-26,ty=y;for(int k=0;k<3;k++){px+=(px<tx)-(px>tx);py+=(py<ty)-(py>ty);}put_player(px,py);if(W[0x2be]==2||W[0x2be]==3||W[0x2be]==7)W[0x2be]=1;}}
   memset(g_btn,0,16);if(i%30<26&&i%13<5)g_btn[0]=1;if(i%30>=28)g_btn[7]=1;step1();
   if(i%500==0){logf_("  end i%d vec %02X%02X live %d room %02X ctrl %02X ",i,W[0x453],W[0x452],live(),W[0x42],g_vert_ext.ctrl);if(live())ents();else logf_("\n");char n[20];sprintf(n,"end_%02d",i/500);ppmv(n);}}
 logf_("TOTAL frames %d checked %ld, added-area wrong px %ld, layout %ld, sprites wrong %ld/%ld, hud broken %ld, own px %ld\n",fr_,tf,ext_bad,setup_bad,spr_bad,spr_n,hud_bad,own_bad);
}
