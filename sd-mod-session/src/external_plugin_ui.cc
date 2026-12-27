#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "external_plugin_ui.h"
#include "external_plugin_runtime.h"
#include "external_plugin_skin.h"
extern "C" unsigned music_fx_view(void) __attribute__((weak));
namespace {
using namespace am_external;
struct Label {std::string text;int x,y,w,h;unsigned font;uint32_t colour;bool center;};
struct Ui {
 Instance*instance=nullptr;uint32_t id=0;unsigned page=0,bank=0;bool generic=false;
 std::map<std::string,UiBitmap>images;size_t bytes=0;
 uint32_t pixels[320*218]{};std::vector<Label>labels;std::string error;uint64_t retry_at=0;
};
/* Card preferences can notify us from a C constructor before this C++
 * translation unit would have constructed a namespace-scope Ui. */
Ui& ui(){static Ui value;return value;}
uint64_t generation=1;
void bind(Instance*p){if(ui().instance!=p){ui().instance=p;ui().images.clear();ui().bytes=0;ui().error.clear();ui().retry_at=0;}}
unsigned wrap(unsigned current,int delta,unsigned count){if(!count)return 0;int n=((int)current+delta)%(int)count;return (unsigned)(n<0?n+(int)count:n);}
bool graphics_on(){return !music_fx_view||music_fx_view()!=0;}
bool author(Instance*p,Skin*skin){return graphics_on()&&!ui().generic&&(skin||p->has_screen());}
std::vector<unsigned>screen_bindings(Instance*p){
 std::vector<unsigned>all;unsigned primary[3];p->screen_controls(primary);
 for(unsigned i:primary)if(i<p->descriptor().parameters.size()&&std::find(all.begin(),all.end(),i)==all.end())all.push_back(i);
 for(unsigned i=0;i<p->descriptor().parameters.size();++i)if(!p->descriptor().parameters[i].readonly&&std::find(all.begin(),all.end(),i)==all.end())all.push_back(i);
 return all;
}
void page_info(Instance*p,Skin*s,unsigned&current,unsigned&total){
 if(s){current=ui().bank+1;total=0;for(unsigned i=0;i<s->page_count();++i){unsigned n=s->control_banks(i);total+=n;if(i<ui().page)current+=n;}}
 else{total=std::max(1u,((unsigned)screen_bindings(p).size()+5)/6);ui().bank%=total;current=ui().bank+1;}
}
void knob_bindings(Instance*p,Skin*s,int shift,unsigned out[3]){
 if(s){s->controls(ui().page,ui().bank,shift!=0,out);return;}
 auto all=screen_bindings(p);for(unsigned k=0;k<3;++k){unsigned at=ui().bank*6+(shift?3:0)+k;out[k]=at<all.size()?all[at]:UINT32_MAX;}
}
struct Call {uint64_t key=0,now=0;int shift=0,delta=0,bank=0;bool capture=false;unsigned*controls=nullptr;const resample_painter*painter=nullptr;};
bool value_text(Instance*p,Skin*s,unsigned index,float value,char*out,unsigned cap){
 if(p->descriptor().id=="vst2:47634d63"&&index>=32&&index<=36){
  // Minicosm's footswitches trigger on either edge; Off/On is not status.
  std::snprintf(out,cap,"Trigger");return true;
 }
 return (s&&s->value_text(index,value,out,cap))||p->value_text(index,value,out,cap);
}
using ButtonBinding=std::pair<unsigned,unsigned>;
std::vector<ButtonBinding>button_bindings(Instance*p,Skin*s){
 std::vector<ButtonBinding>all;
 if(s)for(unsigned i=0;i<s->button_count();++i){unsigned index,steps;if(s->button(i,&index,&steps))all.emplace_back(index,steps);}
 else for(unsigned i=0;i<p->descriptor().parameters.size();++i)if(p->button_parameter(i))all.emplace_back(i,2);
 if(p->descriptor().id=="vst2:47634d63"){
  const unsigned priority[]={15,14,32,31,11,33,34,36,10,30,22,27,26,23,49,35};std::vector<ButtonBinding>ordered;
  for(unsigned index:priority)for(const auto&b:all)if(b.first==index)ordered.push_back(b);
  for(const auto&b:all)if(std::find_if(ordered.begin(),ordered.end(),[&](const ButtonBinding&v){return v.first==b.first;})==ordered.end())ordered.push_back(b);
  all=std::move(ordered);
 }return all;
}
bool button_info(Instance*p,Skin*s,const float*values,unsigned count,const std::vector<ButtonBinding>&buttons,unsigned position,am_external_button*out){
 if(!out||position>=buttons.size())return false;auto binding=buttons[position];unsigned i=binding.first;if(i>=count)return false;
 *out={};out->parameter=i;out->steps=binding.second;out->kind=AM_EXTERNAL_TOGGLE;out->value=values[i];out->enabled=!p->descriptor().parameters[i].readonly;
 std::snprintf(out->name,sizeof out->name,"%s",p->descriptor().parameters[i].name.c_str());
 value_text(p,s,i,values[i],out->text,sizeof out->text);
 if(p->descriptor().id=="vst2:47634d63"){
  if(i==26||i==11)out->release_held=1;
  if(i>=32&&i<=36)out->kind=AM_EXTERNAL_TRIGGER;
  if(i==33&&count>26&&values[26]>=.5f){out->kind=AM_EXTERNAL_MOMENTARY;std::snprintf(out->text,sizeof out->text,"Hold: record");}
  if(i==14&&count>11&&values[11]>=.5f){out->enabled=0;std::snprintf(out->text,sizeof out->text,"Phrase on");}
  if(i>=33&&i<=36&&count>11&&values[11]<.5f){out->enabled=0;std::snprintf(out->text,sizeof out->text,"Phrase off");}
 }
 return true;
}
void prepare(Call&c){uint32_t id=am_external_snapshot_id(c.key);if(ui().id!=id){ui().id=id;ui().page=ui().bank=0;ui().generic=false;ui().instance=nullptr;ui().images.clear();ui().bytes=0;ui().error.clear();ui().retry_at=0;}}
void rect(void*,float x,float y,float w,float h,uint32_t colour){
 int x0=std::max(0,(int)std::floor(x)),y0=std::max(0,(int)std::floor(y));
 int x1=std::min(320,(int)std::ceil(x+w)),y1=std::min(218,(int)std::ceil(y+h));
 for(int py=y0;py<y1;++py)for(int px=x0;px<x1;++px)ui().pixels[py*320+px]=colour|0xff000000u;
}
void picture(void*,const char*path,float x,float y,float w,float h,unsigned frame,unsigned frames){
 if(w<=0||h<=0||!frames||frame>=frames)return;
 auto it=ui().images.find(path);if(it==ui().images.end()){
  UiBitmap image;if(!image_load(path,image,ui().error)){std::string file=path;auto at=file.find_last_of('/');ui().error+=" ("+file.substr(at==std::string::npos?0:at+1)+")";return;}
  auto bytes=image.pixels.size()*4;if(ui().bytes+bytes>64u*1024u*1024u){ui().error="Plugin images exceed 64 MiB";return;}
  ui().bytes+=bytes;it=ui().images.emplace(path,std::move(image)).first;
 }
 auto&b=it->second;if(!b.width||!b.height||b.height%frames){ui().error="Invalid plugin filmstrip";return;}
 unsigned fh=b.height/frames;
 int x0=std::max(0,(int)std::floor(x)),x1=std::min(320,(int)std::ceil(x+w));
 int y0=std::max(0,(int)std::floor(y)),y1=std::min(218,(int)std::ceil(y+h));
 for(int py=y0;py<y1;++py)for(int px=x0;px<x1;++px){
  unsigned sx=(unsigned)std::max(0.f,std::min((float)b.width-1,(px+.5f-x)*b.width/w));
  unsigned sy=(unsigned)std::max(0.f,std::min((float)fh-1,(py+.5f-y)*fh/h))+frame*fh;
  uint32_t src=b.pixels[(size_t)sy*b.width+sx],dst=ui().pixels[py*320+px];unsigned inv=255-(src>>24);
  unsigned r=std::min(255u,((src>>16)&255)+(((dst>>16)&255)*inv+127)/255);
  unsigned g=std::min(255u,((src>>8)&255)+(((dst>>8)&255)*inv+127)/255);
  unsigned a=std::min(255u,(src&255)+((dst&255)*inv+127)/255);
  ui().pixels[py*320+px]=0xff000000u|r<<16|g<<8|a;
 }
}
int controls(void*u,void*instance,void*skin,const float*,unsigned){
 auto&c=*static_cast<Call*>(u);auto*p=static_cast<Instance*>(instance);auto*s=static_cast<Skin*>(skin);bind(p);
 if(!author(p,s))return 0;
 knob_bindings(p,s,c.shift,c.controls);return 1;
}
int step(void*u,void*instance,void*skin,const float*,unsigned){
 auto&c=*static_cast<Call*>(u);auto*p=static_cast<Instance*>(instance);auto*s=static_cast<Skin*>(skin);bind(p);if(!author(p,s))return 0;
 if(s){if(c.bank||c.shift)ui().bank=wrap(ui().bank,c.delta,s->control_banks(ui().page));else{
   // DATA visits every knob bank, then the next author page, in both directions.
   unsigned total=0,current=ui().bank;
   for(unsigned i=0;i<s->page_count();++i){if(i<ui().page)current+=s->control_banks(i);total+=s->control_banks(i);}
   unsigned next=wrap(current,c.delta,total);ui().page=0;
   while(ui().page+1<s->page_count()&&next>=s->control_banks(ui().page)){next-=s->control_banks(ui().page);++ui().page;}
   ui().bank=next;
  }}
 else {unsigned current,total;page_info(p,s,current,total);ui().bank=wrap(ui().bank,c.delta,total);}return 1;
}
int draw(void*u,void*instance,void*skin,const float*values,unsigned count){
 auto&c=*static_cast<Call*>(u);auto*p=static_cast<Instance*>(instance);auto*s=static_cast<Skin*>(skin);bind(p);if(!author(p,s))return 0;
 ui().error.clear();ui().labels.clear();
 if(s){
  std::fill(std::begin(ui().pixels),std::end(ui().pixels),0xff101014u);
  SkinPainter painter;painter.rect=rect;painter.image=picture;
  painter.text=[](void*,const char*t,float x,float y,float w,float h,float font,uint32_t colour,bool center){ui().labels.push_back(Label{t,(int)x,(int)y,(int)w,(int)h,(unsigned)std::max(7.f,font),colour,center});};
  painter.user=p;painter.value_text=[](void*u,unsigned index,float value,char*out,unsigned cap){return static_cast<Instance*>(u)->value_text(index,value,out,cap);};
  s->draw(ui().page,values,count,painter,0,16,320,174);
  unsigned current,total;page_info(p,s,current,total);
  char header[128];std::snprintf(header,sizeof header,"%s | %s | %u/%u",p->descriptor().name.c_str(),s->page_name(ui().page),current,total);
  ui().labels.push_back(Label{header,4,0,312,15,10,0xffdddddd,true});
  unsigned indices[3];knob_bindings(p,s,c.shift,indices);
  for(unsigned k=0;k<3;++k)if(indices[k]<count){unsigned i=indices[k];char value[64]{};
   value_text(p,s,i,values[i],value,sizeof value);
   ui().labels.push_back(Label{p->descriptor().parameters[i].name,(int)k*106+2,192,104,10,9,0xffaaaaaa,true});
   ui().labels.push_back(Label{value,(int)k*106+2,203,104,12,11,0xffdddddd,true});}
 }else {
  sample_screen_frame_t f{};f.pixels=ui().pixels;f.width=f.stride=320;f.height=218;f.area=SAMPLE_SCREEN_PAGE;f.redraw_all=1;f.time_ms=(uint32_t)c.now;f.colour=0xffc247;
  for(auto&pot:f.pots)pot=-1;f.shift=c.shift!=0;
  p->screen_draw(f);for(auto&pixel:ui().pixels)pixel|=0xff000000u;
  unsigned current,total;page_info(p,s,current,total);char header[96];std::snprintf(header,sizeof header,"%s | %u/%u",p->descriptor().name.c_str(),current,total);
  ui().labels.push_back(Label{header,4,0,312,15,10,0xffdddddd,true});
  std::fill(ui().pixels+191*320,std::end(ui().pixels),0xff202020u);
  unsigned indices[3];knob_bindings(p,s,c.shift,indices);
  for(unsigned k=0;k<3;++k)if(indices[k]<count){unsigned i=indices[k];char value[64]{};value_text(p,s,i,values[i],value,sizeof value);
   ui().labels.push_back(Label{p->descriptor().parameters[i].name,(int)k*106+2,192,104,10,9,0xffaaaaaa,true});
   ui().labels.push_back(Label{value,(int)k*106+2,203,104,12,11,0xffdddddd,true});}
 }
 if(!ui().error.empty())return 0;
 if(!image_draw(c.painter->user,ui().pixels,320,218,22)){ui().error=image_error();if(ui().error.empty())ui().error="Image renderer unavailable";return 0;}
 if(c.painter->text)for(const auto&t:ui().labels)c.painter->text(c.painter->user,t.text.c_str(),t.x,t.y+22,t.w,t.h,t.font,t.colour,t.center);
 return 1;
}
}
extern "C" int am_external_ui_controls(uint64_t key,int shift,unsigned out[3]){if(!out)return 0;Call c;c.key=key;c.shift=shift;c.controls=out;prepare(c);return am_external_fx_with_ui(key,&c,controls);}
extern "C" int am_external_ui_page_info(uint64_t key,unsigned*current,unsigned*total){
 if(!current||!total)return 0;Call c;c.key=key;prepare(c);
 struct Info{unsigned*current,*total;}info{current,total};
 return am_external_fx_with_ui(key,&info,[](void*u,void*instance,void*skin,const float*,unsigned)->int{
  auto*p=static_cast<Instance*>(instance);auto*s=static_cast<Skin*>(skin);if(!author(p,s))return 0;bind(p);auto&v=*static_cast<Info*>(u);page_info(p,s,*v.current,*v.total);return 1;
 });
}
extern "C" int am_external_ui_value_text(uint64_t key,unsigned index,char*out,unsigned capacity){
 if(!out||!capacity)return 0;
 struct Format{unsigned index,capacity;char*out;}f{index,capacity,out};
 if(am_external_fx_with_ui(key,&f,[](void*u,void*instance,void*skin,const float*values,unsigned count)->int{
  auto&f=*static_cast<Format*>(u);return f.index<count&&value_text(static_cast<Instance*>(instance),static_cast<Skin*>(skin),f.index,values[f.index],f.out,f.capacity);
 }))return 1;
 // A stopped, busy or bypassed processor still has the requested snapshot.
 return am_external_snapshot_value_text&&am_external_snapshot_value_text(key,index,out,capacity);
}
extern "C" unsigned am_external_ui_button_count(uint64_t key){
 unsigned count=0;am_external_fx_with_ui(key,&count,[](void*u,void*p,void*s,const float*,unsigned)->int{*static_cast<unsigned*>(u)=(unsigned)button_bindings(static_cast<Instance*>(p),static_cast<Skin*>(s)).size();return 1;});return count;
}
extern "C" int am_external_ui_button_info(uint64_t key,unsigned position,am_external_button*out){
 struct Info{unsigned position;am_external_button*out;}info{position,out};
 return am_external_fx_with_ui(key,&info,[](void*u,void*p,void*s,const float*values,unsigned count)->int{
  auto&info=*static_cast<Info*>(u);auto*instance=static_cast<Instance*>(p);auto*skin=static_cast<Skin*>(s);return button_info(instance,skin,values,count,button_bindings(instance,skin),info.position,info.out);
 });
}
extern "C" int am_external_ui_button_parameter(uint64_t key,unsigned index,am_external_button*out){
 struct Info{unsigned index;am_external_button*out;}info{index,out};
 return am_external_fx_with_ui(key,&info,[](void*u,void*p,void*s,const float*values,unsigned count)->int{
  auto&info=*static_cast<Info*>(u);auto*instance=static_cast<Instance*>(p);auto*skin=static_cast<Skin*>(s);auto buttons=button_bindings(instance,skin);
  for(unsigned i=0;i<buttons.size();++i)if(buttons[i].first==info.index)return button_info(instance,skin,values,count,buttons,i,info.out);
  return 0;
 });
}
extern "C" int am_external_ui_buttons_draw(uint64_t key,const resample_painter*p,unsigned page,unsigned held){
 if(!p||!p->rect||!p->text)return 0;
 struct Draw{const resample_painter*p;unsigned page,held;}draw{p,page,held};
 return am_external_fx_with_ui(key,&draw,[](void*u,void*ptr,void*sk,const float*values,unsigned count)->int{
  auto&d=*static_cast<Draw*>(u);auto*p=d.p;auto*instance=static_cast<Instance*>(ptr);auto*skin=static_cast<Skin*>(sk);auto buttons=button_bindings(instance,skin);unsigned pages=std::max(1u,((unsigned)buttons.size()+15)/16);
  char title[96];std::snprintf(title,sizeof title,"%s: buttons %u/%u",instance->descriptor().name.c_str(),d.page+1,pages);
  p->rect(p->user,4,24,312,212,0xffffc247);p->rect(p->user,5,25,310,210,0xff101014);
  p->text(p->user,"Release LOOP: back / DATA: page",8,26,304,14,10,0xffdddddd,1);p->text(p->user,title,8,40,304,14,10,0xffffc247,1);
  for(unsigned pad=0;pad<16;++pad){int x=8+(int)(pad%4)*76,y=56+(3-(int)(pad/4))*40;am_external_button b{};bool valid=button_info(instance,skin,values,count,buttons,d.page*16+pad,&b);
   unsigned on=valid&&b.kind==AM_EXTERNAL_TOGGLE&&(unsigned)std::lround(b.value*(b.steps-1))!=0,down=(d.held>>pad)&1;
   uint32_t colour=down?0xffffc247:!valid||!b.enabled?0xff8a8a92:on?0xff75c888:0xffdddddd;
   p->rect(p->user,x+1,y+1,74,38,down?0xff493515:on?0xff193323:0xff222228);char number[8];std::snprintf(number,sizeof number,"%u",pad+1);p->text(p->user,number,x+3,y+1,16,10,8,colour,0);
   if(valid){p->text(p->user,b.name,x+2,y+11,72,12,9,colour,1);p->text(p->user,b.text,x+2,y+24,72,12,9,colour,1);}
  }
  p->text(p->user,"Pad: toggle / Shift+pad: previous choice",8,218,304,14,9,0xffaaaaaa,1);return 1;
 });
}
extern "C" int am_external_ui_step_shift(uint64_t key,int delta,int bank,int shift){Call c;c.key=key;c.delta=delta;c.bank=bank;c.shift=shift;prepare(c);int used=am_external_fx_with_ui(key,&c,step);if(used)++generation;if(c.capture)am_external_request_capture(key);return used;}
extern "C" int am_external_ui_step(uint64_t key,int delta,int bank){return am_external_ui_step_shift(key,delta,bank,0);}
extern "C" int am_external_ui_draw(uint64_t key,const resample_painter*p,uint64_t now,int shift){
 if(!p)return 0;Call c;c.key=key;c.painter=p;c.now=now;c.shift=shift;prepare(c);if(!graphics_on()||ui().generic)return 0;
 try{
  if(!ui().retry_at||now>=ui().retry_at){
   ui().error.clear();if(am_external_fx_with_ui(key,&c,draw)){ui().retry_at=0;return 1;}
   if(ui().error.empty())ui().error=am_external_fx_ui_error?am_external_fx_ui_error():"Plugin editor unavailable";
   if(ui().error.empty())ui().error="Author screen unavailable";ui().retry_at=now+250;
  }
 }catch(...){ui().error="Cannot render plugin screen";ui().retry_at=now+250;}
 static std::string logged;static unsigned lines=0;
 auto message=std::to_string(ui().id)+":"+ui().error;
 if(message!=logged&&lines<96){logged=message;++lines;std::fprintf(stderr,"PLUGIN_UI_STATUS id=%08x reason=%s\n",ui().id,ui().error.c_str());}
 if(p->rect)p->rect(p->user,0,22,320,218,0xff101014);
 if(p->text){p->text(p->user,"Plugin skin unavailable",6,65,308,24,16,0xffffc247,1);p->text(p->user,ui().error.c_str(),8,99,304,50,11,0xffdddddd,1);p->text(p->user,am_external_snapshot_is_instrument&&am_external_snapshot_is_instrument(key)?"Shift+B3: Params / auto retry":"B3: Params / automatic retry",8,175,304,20,11,0xffaaaaaa,1);}
 return 1; // Keep author mode; only an explicit button chooses Params.
}
extern "C" void am_external_ui_toggle(uint64_t key){if(!graphics_on())return;Call c;c.key=key;prepare(c);ui().generic=!ui().generic;ui().error.clear();ui().retry_at=0;++generation;}
extern "C" void am_external_ui_graphics_changed(){
 ui().images.clear();ui().bytes=0;ui().labels.clear();ui().error.clear();ui().retry_at=0;++generation;
}
extern "C" const char*am_external_ui_error(){return graphics_on()?ui().error.c_str():"";}
extern "C" uint64_t am_external_ui_generation(){return generation;}
extern "C" int am_external_ui_author_mode(uint64_t key){Call c;c.key=key;prepare(c);return graphics_on()&&!ui().generic;}
