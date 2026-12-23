/* Shared PCM spectra and real per-band GR from the audio monitor. No
 * processor object is read on the UI thread; curves use the saved parameters. */
static double fxv_adv_peak_db(double hz,double centre,double q,double db,double rate){
 centre=fmax(10,fmin(centre,rate*.45));double w=6.28318530718*centre/rate,c=cos(w),alpha=sin(w)/(2*q),A=pow(10,db/40);
 double b0=1+alpha*A,b1=-2*c,b2=1-alpha*A,a0=1+alpha/A,a1=-2*c,a2=1-alpha/A;
 double angle=6.28318530718*fmin(hz,rate*.499)/rate,c1=cos(angle),s1=-sin(angle),c2=cos(2*angle),s2=-sin(2*angle);
 double nr=b0+b1*c1+b2*c2,ni=b1*s1+b2*s2,dr=a0+a1*c1+a2*c2,di=a1*s1+a2*s2;
 return 10*log10(fmax(1e-12,(nr*nr+ni*ni)/(dr*dr+di*di)));
}
static void fxv_adv_spectrum(const struct resample_painter*p,const struct mixer_fx_monitor*m,double rate,int top,int height){
 if(!m)return;
 fx_stereo_spectrum(p,m->input_pcm,m->input_right,m->stereo,rate,FXV_X,top,FXV_W,height,0xff386477u);
 fx_stereo_spectrum(p,m->pcm,m->output_right,m->stereo,rate,FXV_X,top,FXV_W,height,0xff5a4419u);
}
static void fxv_adv_gr(const struct resample_painter*p,const struct fx_stage*s,const struct mixer_fx_monitor*m,unsigned bands){
 for(unsigned i=0;i<bands;++i){int x=FXV_X+(int)i*(FXV_W/(int)bands);float gr=m&&m->processor_id==s->native_id?m->band_reduction_db[i]:0;
  const char*label=bands==1?"GR":s->native_id==FX_OWN_DYNAMIC_EQ?(i==0?"Band 1":i==1?"Band 2":"Band 3"):(i==0?"Low":i==1?"Mid":"High");
  int height=(int)lroundf(fminf(24,fmaxf(0,gr))*18/24);char value[24];snprintf(value,sizeof value,"%s %.1f dB",label,gr);
  rect(p,x,147,7,19,DARK);if(height)rect(p,x,166-height,7,height,SEND);
  uint32_t ink=s->native_id==FX_OWN_MULTIBAND&&fxv_page==i?AMBER:WHITE;
  text(p,value,x+10,151,FXV_W/(int)bands-12,12,9,ink,0);
 }
}
static void fxv_advanced(const struct resample_painter*p,const struct fx_stage*s,const struct mixer_fx_monitor*m,double rate,uint32_t identity,uint64_t now){
 rect(p,FXV_X,FXV_Y,FXV_W,FXV_H,PANEL);
 if(s->native_id==FX_OWN_SPACE_VERB){
  fxv_history_push(identity,now,m);fxv_strip(p,FXV_X,91,FXV_W,54,1,0,NAN);
  char caption[64];const char*mode=s->parameter[6]<.25f?"Hall":s->parameter[6]<.75f?"Plate":"Shimmer";
  snprintf(caption,sizeof caption,"%s / actual output tail",mode);text(p,caption,FXV_X,75,FXV_W,12,10,AMBER,0);
  snprintf(caption,sizeof caption,"Decay %.1fs / Mix %.0f%%",fx_advanced_value(s->native_id,0,s->parameter[0]),100*s->parameter[2]);text(p,caption,FXV_X,150,FXV_W,13,10,WHITE,0);return;
 }
 if(s->native_id==FX_OWN_MULTIBAND&&fxv_page<3){
  int edge[4]={FXV_X,fxv_x_for_hz(fx_advanced_value(s->native_id,18,s->parameter[18])),
      fxv_x_for_hz(fx_advanced_value(s->native_id,19,s->parameter[19])),FXV_X+FXV_W};
  rect(p,edge[fxv_page],91,edge[fxv_page+1]-edge[fxv_page],50,0xff30291eu);
 }
 fxv_adv_spectrum(p,m,rate,91,50);
 if(s->native_id==FX_OWN_DYNAMIC_EQ){
  rect(p,FXV_X,108,FXV_W,1,DARK);int before_static=-1,before_dynamic=-1;
  for(int x=0;x<FXV_W;++x){double hz=20*pow(1000.,(double)x/(FXV_W-1)),a=0,b=0;
   for(unsigned band=0;band<3;++band){unsigned at=band*6;double f=fx_advanced_value(s->native_id,at,s->parameter[at]),q=fx_advanced_value(s->native_id,at+4,s->parameter[at+4]),gain=fx_advanced_value(s->native_id,at+1,s->parameter[at+1]);
    float gr=m&&m->processor_id==s->native_id?m->band_reduction_db[band]:0;
    a+=fxv_adv_peak_db(hz,f,q,gain,rate);b+=fxv_adv_peak_db(hz,f,q,gain-gr,rate);}
   int ya=91+(int)lround((12-fmax(-24,fmin(12,a)))*50/36),yb=91+(int)lround((12-fmax(-24,fmin(12,b)))*50/36);
   if(before_static<0)before_static=ya;
   if(before_dynamic<0)before_dynamic=yb;
   rect(p,FXV_X+x,ya<before_static?ya:before_static,1,abs(ya-before_static)+1,WHITE);
   rect(p,FXV_X+x,yb<before_dynamic?yb:before_dynamic,1,abs(yb-before_dynamic)+1,AMBER);before_static=ya;before_dynamic=yb;
  }text(p,"Static / Dynamic",FXV_X,75,FXV_W,12,10,AMBER,0);fxv_adv_gr(p,s,m,3);
 }else if(s->native_id==FX_OWN_MULTIBAND){
  for(unsigned i=18;i<=19;++i){int x=fxv_x_for_hz(fx_advanced_value(s->native_id,i,s->parameter[i]));rect(p,x,89,1,54,WHITE);}
  int edge[4]={FXV_X,fxv_x_for_hz(fx_advanced_value(s->native_id,18,s->parameter[18])),
      fxv_x_for_hz(fx_advanced_value(s->native_id,19,s->parameter[19])),FXV_X+FXV_W};
  for(unsigned band=0;band<3;++band){
   int left=edge[band],width=edge[band+1]-left;
   float threshold=fx_advanced_value(s->native_id,band*6,s->parameter[band*6]);
   uint32_t ink=fxv_page==band?AMBER:WHITE;
   /* All three thresholds share the spectrum's -72..0 dBFS scale.
    * Band GR below remains a separate reduction measurement. */
   int y=91+(int)lroundf(-threshold*50/72);
   rect(p,left+2,y,width-4,1,ink);
   if(fxv_page==band){
    rect(p,left,89,width,1,AMBER);rect(p,left,142,width,1,AMBER);
    rect(p,left,89,1,54,AMBER);rect(p,left+width-1,89,1,54,AMBER);
   }
   char caption[32];const char*name=band==0?"L":band==1?"M":"H";
   snprintf(caption,sizeof caption,"%s TH %.1f dB",name,threshold);
   text(p,caption,FXV_X+(int)band*(FXV_W/3),75,FXV_W/3-2,12,9,ink,0);
  }
  fxv_adv_gr(p,s,m,3);
 }else {
  float f=fx_advanced_value(s->native_id,0,s->parameter[0]),width=fx_advanced_value(s->native_id,3,s->parameter[3]);
  int l=fxv_x_for_hz(f/pow(2,width*.5)),r=fxv_x_for_hz(f*pow(2,width*.5));rect(p,l,89,1,54,WHITE);rect(p,r,89,1,54,WHITE);
  text(p,s->parameter[6]<.5f?"Split / Detector band":"Wideband / Detector band",FXV_X,75,FXV_W,12,10,AMBER,0);fxv_adv_gr(p,s,m,1);
 }
}
