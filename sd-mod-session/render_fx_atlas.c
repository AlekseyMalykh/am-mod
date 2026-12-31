#define main layout_fixture_main
#include "check_fx_layout.c"
#undef main
static FILE*labels;
int am_deck_blit(void*g,const uint32_t*img){
 assert(g==pixels);
 for(int i=0;i<94;i++)memcpy(pixels+320*(74+i)+12,img+296*i,296*4);
 return 1;
}
static void label(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t c,int centre){
 assert(u==pixels&&x>=0&&y>=0&&x+w<=320&&y+h<=240);
 if(labels&&s&&*s)fprintf(labels,"%d %d %d %d %u %08x %d %s\n",x,y,w,h,size,c,centre,s);
}
int main(int argc,char**argv){
 assert(argc==2);struct resample_painter p={pixels,draw_rect,label};static struct mixer_fx_monitor m;
 char file[512];visual_transport=1;
 for(unsigned k=0;k<=fx_mixer_catalog_count()+1;k++){
  mixer_defaults(&accepted);accepted.track[0].fx.count=1;
  struct fx_stage*s=accepted.track[0].fx.stage;
  struct mixer_view_state v={0};v.project=&accepted;v.fx_editing=v.fx_parameters=v.fx_illustrated=v.selected=1;v.page=MIXER_KNOB_FX;v.rate=48000;v.fx_signal=&m;
  if(k>=fx_mixer_catalog_count()){
   v.master=1;v.fx_slot=MIXER_COMP_SLOT;v.comp.visible=v.comp.available=1;v.comp.type=k==fx_mixer_catalog_count();
   v.comp.threshold=-18;v.comp.gain=2;v.comp.ratio=3;v.comp.attack=10;v.comp.release=250;v.comp.knee=4;
   puts(v.comp.type?"Sample Comp (Master)":"Sample Comp (Duck)");
  }else{
   assert(fx_mixer_catalog_stage(k,48000,s));puts(k?fx_mixer_catalog_at(k)->name:"Graphic EQ");
   if(!k){s->eq.count=3;s->eq.band[0]=(struct fx_eq_band){180,4,1,FX_EQ_BELL,1};s->eq.band[1]=(struct fx_eq_band){920,-5,1.3,FX_EQ_BELL,1};s->eq.band[2]=(struct fx_eq_band){5400,3,1,FX_EQ_BELL,1};}
  }
  if(k==26){s->parameter[0]=1.f/8.f;}
  m.processor_id=s->native_id;
  for(unsigned i=0;i<MIXER_FX_MONITOR_FRAMES;i++){
   double t=i*6.28318530718/48000;
   m.input_pcm[i]=m.input_right[i]=.32*sin(340*t)+.19*sin(170*t)+.08*sin(2120*t);
   m.pcm[i]=m.output_right[i]=.26*sin(340*t+.6)+.13*sin(170*t)+.05*sin(2120*t);
  }
  m.stereo=1;
  for(int j=0;j<=96;j++){
   v.now_ms=1000+40*j;
   float level=.1+.8*expf(-.19f*(j%15));
   v.comp.input_peak=m.input_peak=level;v.comp.output_peak=m.output_peak=level*.74f;
   v.comp.level=20*log10f(level);v.comp.reduction=m.gain_reduction_db=level*9;
   m.key_peak=level*.7f;for(int b=0;b<3;b++)m.band_reduction_db[b]=level*(5+b*3);
   if(j==96){snprintf(file,sizeof file,"%s/%02u.labels",argv[1],k);labels=fopen(file,"w");assert(labels);}
   memset(pixels,0,sizeof pixels);mixer_view_paint(&v,&p);
  }
  fclose(labels);labels=NULL;
  snprintf(file,sizeof file,"%s/%02u.argb",argv[1],k);FILE*f=fopen(file,"wb");assert(f);assert(fwrite(pixels,4,320*240,f)==320*240);fclose(f);
  /* Render all layers against the real image path and test Bypass after it. */
  unsigned pages=k&&k<fx_mixer_catalog_count()?fx_catalog_page_count(fx_mixer_catalog_at(k)):1;
  for(unsigned j=0;j<2*pages;j++){
   v.parameter_page=j/2;v.shifted=j%2;
   mixer_view_paint(&v,&p);
  }
  v.parameter_page=v.shifted=0;
  if(k<fx_mixer_catalog_count())s->bypass=1;else v.comp.bypass=1;
  v.now_ms+=20000;mixer_view_paint(&v,&p);
  if(k<fx_mixer_catalog_count()&&fx_print_index(s->native_id)>=0){
   for(int y=80;y<162;y++)for(int x=18;x<100;x++){
    unsigned c=pixels[y*320+x];assert((c&255)==((c>>8)&255)&&(c&255)==((c>>16)&255));
   }
  }
 }

 for(unsigned k=56;k<58;++k){
  snprintf(file,sizeof file,"%s/%02u.labels",argv[1],k);labels=fopen(file,"w");assert(labels);
  memset(pixels,0,sizeof pixels);
  if(k==56){puts("Note");mixer_view_tuner_ex(&p,"A01  Piano",1,440,"","Orig note");}
  else {puts("Key");mixer_view_sample_key(&p,"Synth",0,32);}
  fclose(labels);labels=NULL;
  snprintf(file,sizeof file,"%s/%02u.argb",argv[1],k);FILE*f=fopen(file,"wb");assert(f);assert(fwrite(pixels,4,320*240,f)==320*240);fclose(f);
 }
}
