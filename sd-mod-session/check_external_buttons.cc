#define main external_runtime_regression_main
#include "check_external_runtime.cc"
#undef main
static unsigned read_index;
static float actual_value;
static int read_button_value(void*,void*instance,void*,const float*,unsigned){actual_value=static_cast<am_external::Instance*>(instance)->parameter_values()[read_index];return 1;}
static std::string xml_text(const char*text){std::string out;for(;*text;++text){if(*text=='&')out+="&amp;";else if(*text=='<')out+="&lt;";else if(*text=='>')out+="&gt;";else if(*text=='\"')out+="&quot;";else out+=*text;}return out;}
static void capture_popup(uint64_t ref,const char*directory){
 std::ofstream svg(std::string(directory)+"/minicosm-popup.svg");assert(svg);svg<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"320\" height=\"240\" viewBox=\"0 0 320 240\"><rect width=\"320\" height=\"240\" fill=\"#303038\"/>\n";
 struct Capture{std::ofstream*svg;unsigned index;}capture{&svg,0};resample_painter painter{};painter.user=&capture;
 painter.rect=[](void*u,int x,int y,int w,int h,uint32_t rgb){auto&c=*static_cast<Capture*>(u);assert(x>=0&&y>=0&&x+w<=320&&y+h<=240);char colour[16];std::snprintf(colour,sizeof colour,"#%06x",rgb&0xffffff);*c.svg<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h<<"\" fill=\""<<colour<<"\"/>\n";};
 painter.text=[](void*u,const char*text,int x,int y,int w,int h,unsigned font,uint32_t rgb,int center){auto&c=*static_cast<Capture*>(u);assert(x>=0&&y>=0&&x+w<=320&&y+h<=240);char colour[16];std::snprintf(colour,sizeof colour,"#%06x",rgb&0xffffff);unsigned id=++c.index;
  *c.svg<<"<defs><clipPath id=\"t"<<id<<"\"><rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h<<"\"/></clipPath></defs><text x=\""<<(center?x+w/2:x)<<"\" y=\""<<(y+(h-(int)font)/2+(int)font)<<"\" font-family=\"DejaVu Sans\" font-size=\""<<font<<"\" text-anchor=\""<<(center?"middle":"start")<<"\" fill=\""<<colour<<"\" clip-path=\"url(#t"<<id<<")\">"<<xml_text(text)<<"</text>\n";
 };
 assert(am_external_ui_buttons_draw(ref,&painter,0,0));svg<<"</svg>\n";
}
int main(int argc,char**argv){
 assert(argc==5);am_external::CatalogOptions options;options.card_root=argv[1];options.cache_root=argv[2];options.probe={"qemu-aarch64","-L",argv[4],argv[3]};
 assert(am_external::start_catalog(options));for(unsigned i=0;i<6000&&am_external_scan_status()==1;++i){am_external_tick();std::this_thread::sleep_for(std::chrono::milliseconds(5));}assert(am_external_scan_status()==2);
 for(unsigned plugin=0;plugin<am_external_catalog_count();++plugin){
  const auto*entry=am_external_catalog_at(plugin);fx_stage stage{};assert(am_external_catalog_stage(plugin,44100,&stage));
  fx_chain_config chain{};chain.count=1;chain.stage[0]=stage;auto*p=fx_program_prepare(&chain,44100,nullptr);assert(p);auto*exchange=fx_exchange_create();assert(exchange&&fx_exchange_seed(exchange,p));
  unsigned count=am_external_ui_button_count(stage.external_state);bool minicosm=std::strstr(entry->name,"Minicosm")!=nullptr;
  if(minicosm||std::strstr(entry->name,"Sinewz")||std::strstr(entry->name,"Rodent"))assert(count);
  if(minicosm)if(const char*dir=std::getenv("AM_BUTTON_CAPTURE_DIR"))capture_popup(stage.external_state,dir);
  for(unsigned i=0;i<count;++i){am_external_button b{};assert(am_external_ui_button_info(stage.external_state,i,&b)&&b.parameter<am_external_parameter_count(entry->id)&&b.steps>=2&&*b.name&&*b.text);}
  mixer_project project{},submitted{};mixer_defaults(&project);project.track[0].fx=chain;
  mixer_control_ops ops{&submitted,[](void*u,const mixer_project*p,uint64_t old,uint64_t*revision){*static_cast<mixer_project*>(u)=*p;*revision=old+1;return 1;}};
  auto*c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,10)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
  auto button=[&](mixer_action a){auto t=mixer_control_ticket(c);assert(mixer_control_button(c,a,1,t));mixer_control_button(c,a,0,t);};button(MIXER_KNOB);button(MIXER_SELECT);auto ticket=mixer_control_ticket(c);
  assert(mixer_control_button(c,MIXER_LOOP,1,ticket));mixer_view_state view{};mixer_control_view(c,0,&view);assert(view.plugin_buttons==(count!=0));
  if(count){
   am_external_button b{};assert(am_external_ui_button_info(stage.external_state,0,&b));
   if(b.enabled&&b.kind==AM_EXTERNAL_TOGGLE){
    assert(mixer_control_pad(c,0,1,ticket)&&mixer_control_pad(c,0,1,ticket)&&mixer_control_pad(c,0,0,ticket));mixer_project draft{};int pending;
    assert(mixer_control_source_snapshot(c,&draft,&pending)&&pending);
    unsigned expected=((unsigned)std::lround(b.value*(b.steps-1))+1)%b.steps;assert(std::fabs(am_external_stage_value(draft.track[0].fx.stage[0].external_state,b.parameter)-(float)expected/(b.steps-1))<1e-6);
   }
   assert(mixer_control_pad(c,7,1,ticket));assert(mixer_control_button(c,MIXER_SHIFT,1,ticket)==0);
   assert(mixer_control_cc(c,0x64,1,ticket));mixer_control_button(c,MIXER_SHIFT,0,ticket);
   mixer_control_view(c,0,&view);assert(view.selected==1&&view.primary==0);
   assert(mixer_control_button(c,MIXER_LOOP,0,ticket)&&mixer_control_pad(c,7,0,ticket));mixer_control_view(c,0,&view);assert(!view.plugin_buttons&&view.selected==1);
  }else assert(mixer_control_button(c,MIXER_LOOP,0,ticket));
  mixer_control_destroy(c);
  float pcm[512]{};auto process=[&](){fx_exchange_process(exchange,pcm,256);};
  // Drain controller commands before testing the queue directly.
  for(unsigned n=0;n<64;++n)process();
  auto actual=[&](unsigned index){read_index=index;assert(am_external_fx_with_ui(stage.external_state,nullptr,read_button_value));return actual_value;};
  if(minicosm){
   float old=actual(32);assert(am_external_fx_button(stage.external_state,32,AM_EXTERNAL_TRIGGER,1));assert(am_external_fx_button(stage.external_state,32,AM_EXTERNAL_TRIGGER,1));assert(am_external_fx_button(stage.external_state,32,AM_EXTERNAL_TRIGGER,0));
   process();assert(actual(32)==(old>=.5f?0.f:1.f));process();assert(actual(32)==old);
   assert(am_external_fx_button_set(stage.external_state,11,1));assert(am_external_fx_button_set(stage.external_state,26,1));
   assert(am_external_fx_button(stage.external_state,33,AM_EXTERNAL_MOMENTARY,1));assert(am_external_fx_button(stage.external_state,33,AM_EXTERNAL_MOMENTARY,0));
   assert(am_external_fx_button_set(stage.external_state,26,0));assert(am_external_fx_button_set(stage.external_state,11,0));
   process();assert(actual(11)==1);process();assert(actual(26)==1);process();assert(actual(33)==1);process();assert(actual(33)==0);process();assert(actual(26)==0);process();assert(actual(11)==0);
   assert(am_external_fx_button(stage.external_state,33,AM_EXTERNAL_MOMENTARY,1));for(unsigned i=0;i<47;++i)assert(am_external_fx_button(stage.external_state,32,AM_EXTERNAL_TRIGGER,1));assert(!am_external_fx_button(stage.external_state,32,AM_EXTERNAL_TRIGGER,1));
   assert(am_external_fx_button(stage.external_state,33,AM_EXTERNAL_MOMENTARY,0));for(unsigned n=0;n<49;++n)process();assert(actual(33)==0);
   puts("PASS Minicosm command FIFO: two fast taps survive coalescing, no trigger on pad-up, Phrase/Burst/Rec order, bounded overflow and reserved momentary release");
   // Fresh controller; leave the audio project unchanged to reproduce rapid
   // Phrase On -> Burst On -> press/release before project acknowledgement.
   c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,11)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
   button(MIXER_KNOB);button(MIXER_SELECT);ticket=mixer_control_ticket(c);assert(mixer_control_button(c,MIXER_LOOP,1,ticket));
   for(unsigned pad:{4u,12u}){assert(mixer_control_pad(c,pad,1,ticket)&&mixer_control_pad(c,pad,0,ticket));}
   assert(mixer_control_pad(c,5,1,ticket));assert(mixer_control_button(c,MIXER_LOOP,0,ticket));assert(mixer_control_pad(c,5,0,ticket));
   process();assert(actual(11)==1);process();assert(actual(26)==1);process();assert(actual(33)==1);process();assert(actual(33)==0);
   assert(mixer_control_button(c,MIXER_LOOP,1,ticket));assert(mixer_control_pad(c,5,1,ticket));assert(mixer_control_cc(c,0x64,1,ticket));
   mixer_control_close(c);assert(mixer_control_pad(c,5,0,ticket));process();assert(actual(33)==1);process();assert(actual(33)==0);mixer_control_destroy(c);
   puts("PASS Loop+pad Minicosm Burst: release Loop, change page and close keep the original release owner; pads never select tracks");
   assert(am_external_fx_button_set(stage.external_state,15,1));process();assert(actual(15)==1);
   c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,12)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
   button(MIXER_KNOB);button(MIXER_SELECT);button(MIXER_B3);ticket=mixer_control_ticket(c);assert(mixer_control_cc(c,0x64,2,ticket));
   for(unsigned reset=0;reset<2;++reset){
    assert(mixer_control_button(c,MIXER_LOOP,1,ticket));assert(mixer_control_pad(c,0,1,ticket)&&mixer_control_pad(c,0,0,ticket));assert(mixer_control_button(c,MIXER_LOOP,0,ticket));
    if(reset)assert(mixer_control_reset(c,0x10,1,ticket));
    else{mixer_control_button(c,MIXER_SHIFT,1,ticket);assert(mixer_control_cc(c,0x10,127,ticket));mixer_control_button(c,MIXER_SHIFT,0,ticket);}
    process();assert(actual(15)==0);process();assert(actual(15)==1);
   }
   mixer_control_destroy(c);puts("PASS a knob edit or reset after Loop+pad supersedes queued latch state, even before project acknowledgement");
  }
  std::printf("PASS universal Loop+pad %s: %u actions, bindings/labels, toggle once, page ownership and paired releases\n",entry->name,count);fx_exchange_destroy(exchange);
 }
 if(am_external_instrument_count()){
  auto ref=am_external_instrument_state(0);assert(ref&&am_external_instrument_select(0,0,ref));unsigned buttons=am_external_ui_button_count(ref);
  mixer_project project{},submitted{};mixer_defaults(&project);project.external_instrument_count=1;project.external_instrument[0].state=ref;
  mixer_control_ops ops{&submitted,[](void*u,const mixer_project*p,uint64_t old,uint64_t*revision){*static_cast<mixer_project*>(u)=*p;*revision=old+1;return 1;}};
  auto*c=mixer_control_create(&ops,44100);assert(c&&mixer_control_confirm(c,&project,1,20)&&mixer_control_open(c,1,0));auto ticket=mixer_control_ticket(c);
  assert(mixer_control_pad(c,12,1,ticket)&&mixer_control_pad(c,12,0,ticket));mixer_view_state view{};mixer_control_view(c,0,&view);assert(view.synth_page&&mixer_control_plugin_editor(c));
  assert(mixer_control_button(c,MIXER_LOOP,1,ticket));mixer_control_view(c,0,&view);assert(view.plugin_buttons==(buttons!=0));
  if(buttons){assert(mixer_control_pad(c,0,1,ticket));assert(mixer_control_button(c,MIXER_LOOP,0,ticket));assert(mixer_control_pad(c,0,0,ticket));mixer_control_view(c,0,&view);assert(view.synth_page&&!view.plugin_buttons);}
  else assert(mixer_control_button(c,MIXER_LOOP,0,ticket));
  mixer_control_destroy(c);assert(am_external_instrument_select(0,0,0));float l[256]{},r[256]{};am_synth_render_add(l,r,256);assert(am_external_instrument_select(0,0,0));
  std::printf("PASS CLAP instrument explicit binary switches and Loop ownership: %u actions\n",buttons);
 }
}
