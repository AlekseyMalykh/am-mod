/* Pixel-native receiver drawings; Mode changes both the DSP and the object. */
#include "fx_radio.h"
static void fxv_radio(const struct resample_painter*p,const struct fx_stage*s,const struct mixer_fx_monitor*m){
 unsigned mode=fx_radio_mode(fxv_p(s,0));uint32_t lit=fxv_idle?0xff53616au:0xfff2bb64u;
 text(p,fx_radio_name(mode),FXV_X+6,FXV_Y+2,170,11,10,lit,1);
 if(mode==0){
  /* Bakelite handset: curved handle and two perforated ear cups. */
  fxv_line(p,55,FXV_Y+56,75,FXV_Y+34,16,0xff78848cu);
  fxv_line(p,75,FXV_Y+34,132,FXV_Y+34,16,0xff78848cu);
  fxv_line(p,132,FXV_Y+34,152,FXV_Y+56,16,0xff78848cu);
  fxv_line(p,55,FXV_Y+56,75,FXV_Y+34,10,0xff28353du);
  fxv_line(p,75,FXV_Y+34,132,FXV_Y+34,10,0xff28353du);
  fxv_line(p,132,FXV_Y+34,152,FXV_Y+56,10,0xff28353du);
  fxv_line(p,76,FXV_Y+31,130,FXV_Y+31,3,lit);
  fxv_disc(p,54,FXV_Y+57,17,0xff737a80u);fxv_disc(p,54,FXV_Y+57,14,0xff222a31u);
  fxv_disc(p,153,FXV_Y+57,17,0xff737a80u);fxv_disc(p,153,FXV_Y+57,14,0xff222a31u);
  for(int c=0;c<2;++c)for(int row=-1;row<=1;++row)for(int col=-1;col<=1;++col)
   fxv_disc(p,(c?153:54)+col*6,FXV_Y+57+row*6,1,lit);
  for(int k=0;k<8;++k)fxv_line(p,69+k*9,FXV_Y+81+(k&1?3:0),78+k*9,FXV_Y+81+(k&1?0:3),2,0xff737a80u);
 }else if(mode==1){
  rect(p,75,FXV_Y+15,7,20,0xffa4adb3u);rect(p,76,FXV_Y+10,5,10,0xff39434au);
  rect(p,65,FXV_Y+28,85,57,0xff182c24u);rect(p,68,FXV_Y+31,79,51,0xff395b45u);
  rect(p,76,FXV_Y+37,61,15,0xff111d16u);
  text(p,"CH 01",77,FXV_Y+39,58,11,9,lit,1);
  for(int k=0;k<5;++k)rect(p,77,FXV_Y+58+k*4,45,2,0xff182c24u);
  fxv_disc(p,133,FXV_Y+66,7,0xff141e18u);fxv_disc(p,133,FXV_Y+66,3,lit);
  rect(p,60,FXV_Y+40,5,19,0xffa4adb3u);
 }else{
  rect(p,35,FXV_Y+26,143,58,0xff30251du);rect(p,38,FXV_Y+29,137,52,0xffa77b48u);
  fxv_disc(p,72,FXV_Y+55,22,0xff4b3526u);fxv_disc(p,72,FXV_Y+55,19,0xff1d2428u);
  for(int k=-3;k<=3;++k)rect(p,56,FXV_Y+55+k*5,32,1,0xff896943u);
  rect(p,104,FXV_Y+35,61,14,0xff242b27u);
  for(int k=0;k<9;++k)rect(p,108+k*6,FXV_Y+38,1,k&1?5:8,0xffb7ba8du);
  rect(p,109+(int)(fxv_p(s,1)*48),FXV_Y+36,2,11,lit);
  fxv_disc(p,136,FXV_Y+65,12,0xff352e24u);fxv_disc(p,136,FXV_Y+65,9,lit);
 }
 static const unsigned index[3]={1,2,4};static const char*const label[3]={"TONE","DRIVE","MIX"};
 for(unsigned k=0;k<3;++k){int cx=211+(int)k*36;
  fxv_pedal_knob(p,cx,FXV_Y+43,fxv_p(s,index[k]),0xff66747fu,fxv_caps[2]);
  text(p,label[k],cx-17,FXV_Y+61,34,8,7,lit,1);
 }
 float peak=!fxv_idle&&m?m->output_peak:0;
 int width=fxv_level_h(peak,93);rect(p,199,FXV_Y+80,94,4,0xff1e2931u);
 if(width)rect(p,199,FXV_Y+80,width,4,lit);
}
