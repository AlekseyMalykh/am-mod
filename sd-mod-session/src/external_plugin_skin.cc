#include "external_plugin_skin.h"
#include "third_party/nlohmann/json.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
namespace am_external {
namespace {
using Json=nlohmann::json;
void need(bool ok,const char*why){if(!ok)throw std::runtime_error(why);}
Json read_json(const std::string&path){
 std::ifstream in(path,std::ios::binary|std::ios::ate);need((bool)in,"Author skin file is missing");
 auto n=in.tellg();need(n>=0&&n<=4*1024*1024,"Author skin file exceeds size limit");
 std::string text((std::size_t)n,'\0');in.seekg(0);in.read(&text[0],n);need((bool)in,"Cannot read author skin");
 return Json::parse(text);
}
uint32_t colour(const std::string&text){need(text.size()<=8,"Invalid skin colour");if(text.empty())return 0;
 need(text.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos,"Invalid skin colour");return (uint32_t)std::stoul(text,nullptr,16);}
int parameter(const std::string&handle){
 if(handle.compare(0,10,"Parameter "))return -1;
 unsigned index=0;char extra=0;return std::sscanf(handle.c_str()+10,"%u%c",&index,&extra)==1&&index<4096?(int)index:-1;
}
struct Widget {
 enum Kind{Rect,Image,Knob,Button,Label,Focus}kind=Rect;
 float x=0,y=0,w=0,h=0,font=16;uint32_t colour=0;
 int parameter=-1;unsigned frames=1,button=1,buttons=1;
 bool invert=false,center=false,value=false,only_focus=false;
 std::string image,off,text;
};
struct Page {std::string name;float w=0,h=0;std::vector<Widget>widgets;std::vector<unsigned>controls;};
}
struct Skin::Impl {
 std::string root;unsigned parameters=0;
 std::map<std::string,Json>definitions;
 std::vector<Page>pages;std::vector<std::string>images;
 std::vector<std::pair<unsigned,unsigned>>buttons;
 std::map<unsigned,std::vector<std::string>>replacements;
 std::string asset(const std::string&name){
  if(name.empty())return {};
  need(name.size()<512&&name[0]!='/'&&name.find('\\')==std::string::npos&&name.find(':')==std::string::npos,"Invalid author image path");
  std::istringstream parts(name);std::string part;
  while(std::getline(parts,part,'/'))need(!part.empty()&&part!="."&&part!="..","Author image path escapes skin");
  std::string path=root+"/Plugin Skins/"+name;
  std::ifstream file(path,std::ios::binary);need((bool)file,"Author skin image is missing");
  if(std::find(images.begin(),images.end(),path)==images.end()){need(images.size()<512,"Too many author images");images.push_back(path);}return path;
 }
 void definition(Page&page,const Json&def,float x,float y,int bound,
                 const std::map<std::string,std::string>&handles,unsigned depth,float width=0,float height=0){
  need(depth<=24,"Recursive author component definition");
  if(depth==0)for(const auto&component:def.value("componentsData",Json::array())){
   std::istringstream bounds(component.at("bounds").at("bounds").get<std::string>());float dx,dy,w,h;
   need(bool(bounds>>dx>>dy>>w>>h)&&std::isfinite(dx)&&std::isfinite(dy)&&std::isfinite(w)&&std::isfinite(h),"Invalid author page bounds");
   page.w=std::max(page.w,dx+w);page.h=std::max(page.h,dy+h);
  }
  const auto bg=def.value("backgroundData",Json::object()).value("unfocussed",Json::object());
  auto background=asset(bg.value("image",std::string()));
  if(depth==0&&!background.empty()){
   std::ifstream png(background,std::ios::binary);unsigned char header[24]{};png.read((char*)header,sizeof header);
   static const unsigned char signature[8]={137,80,78,71,13,10,26,10};
   need(png.gcount()==24&&std::equal(signature,signature+8,header)&&std::string((char*)header+12,4)=="IHDR","Invalid author background PNG");
   auto dimension=[&](unsigned at){return (uint32_t(header[at])<<24)|(uint32_t(header[at+1])<<16)|(uint32_t(header[at+2])<<8)|header[at+3];};
   unsigned w=dimension(16),h=dimension(20);need(w&&h&&w<=8192&&h<=8192,"Invalid author background size");
   page.w=std::max(page.w,(float)w);page.h=std::max(page.h,(float)h);
  }
  Widget back;back.x=x;back.y=y;back.w=depth?width:page.w;back.h=depth?height:page.h;back.colour=colour(bg.value("colour",std::string("0")));
  if(back.colour>>24)page.widgets.push_back(back);
  if(!background.empty()){back.kind=Widget::Image;back.image=background;page.widgets.push_back(back);}
  for(const auto&component:def.value("componentsData",Json::array())){
   need(page.widgets.size()<4096,"Too many author skin components");
   auto bounds=component.at("bounds");need(bounds.value("boundsType",std::string("Absolute"))=="Absolute","Unsupported author skin bounds");
   Widget w;w.x=x;w.y=y;w.parameter=bound;std::istringstream b(bounds.at("bounds").get<std::string>());float dx,dy;
   need(bool(b>>dx>>dy>>w.w>>w.h)&&std::isfinite(dx)&&std::isfinite(dy)&&std::isfinite(w.w)&&std::isfinite(w.h)&&w.w>=0&&w.h>=0&&w.w<=8192&&w.h<=8192,"Invalid author skin bounds");
   w.x+=dx;w.y+=dy;
   if(depth==0){page.w=std::max(page.w,w.x+w.w);page.h=std::max(page.h,w.y+w.h);}
   auto local=handles;
   auto remaps=component.value("handle remapping",Json::object()).value("map",Json::array());
   for(const auto&map:remaps){auto value=map.at("value").get<std::string>();auto old=handles.find(value);local[map.at("key").get<std::string>()]=old==handles.end()?value:old->second;}
   const auto&data=component.at("componentData");auto props=data.value("data",Json::object());auto type=data.at("type").get<std::string>();
   auto handle=props.value("handleName",std::string("Data"));auto mapped=local.find(handle);int index=parameter(mapped==local.end()?handle:mapped->second);
   if(index>=0){need((unsigned)index<parameters,"Author skin parameter is outside plugin");w.parameter=index;}
   w.only_focus=bounds.value("whenVisible",std::string("Always"))=="WhenFocussed";
   auto custom=definitions.find(type);
   if(custom!=definitions.end()){definition(page,custom->second,w.x,w.y,w.parameter,local,depth+1,w.w,w.h);continue;}
   if(type=="Image"){w.kind=Widget::Image;w.image=asset(props.value("image",std::string()));}
   else if(type=="Knob"){
    need(props.value("knobType",std::string("FilmStrip"))=="FilmStrip","Unsupported author knob drawing");
    w.kind=Widget::Knob;w.image=asset(props.at("filmStrip").get<std::string>());w.frames=props.at("numFrames").get<unsigned>();
    need(w.frames&&w.frames<=1024,"Invalid author filmstrip");w.invert=props.value("invert",false);
   }else if(type=="Button"){
    w.kind=Widget::Button;w.image=asset(props.value("onImage",std::string()));w.off=asset(props.value("offImage",std::string()));
    w.button=props.value("buttonId",1u);w.buttons=props.value("numButtonsInGroup",1u);need(w.buttons&&w.buttons<=1024,"Invalid author button group");
   }else if(type=="Label"){
    w.kind=Widget::Label;auto style=props.value("textStyle",Json::object());w.font=style.value("font",Json::object()).value("height",16.f);
    need(std::isfinite(w.font)&&w.font>0&&w.font<=512,"Invalid author label size");w.colour=colour(style.value("colour",std::string("ffffffff")));
    w.center=style.value("justification",std::string()).find("horizontallyCentred")!=std::string::npos;
    w.value=props.value("type",std::string())=="Value";w.text=props.value("text",std::string());
   }else if(type=="Focus"){w.kind=Widget::Focus;w.colour=colour(props.value("outlineColour",std::string("ffffffff")));}
   else throw std::runtime_error("Unsupported author skin component: "+type);
   page.widgets.push_back(std::move(w));
  }
 }
};
Skin::Skin(std::unique_ptr<Impl>p):p_(std::move(p)){}
Skin::~Skin()=default;
std::unique_ptr<Skin>Skin::load(const std::string&root,unsigned parameters,std::string&error)noexcept{
 try{
  need(parameters<=4096,"Invalid plugin parameter count");auto data=read_json(root+"/Plugin Skins/TUI.json").at("pageData");
  std::unique_ptr<Impl>p(new Impl);p->root=root;p->parameters=parameters;
  for(const auto&d:data.value("componentDefinitions",Json::object()).value("localComponentDefinitions",Json::array())){
   need(p->definitions.size()<512,"Too many author component definitions");need(p->definitions.emplace(d.at("key").get<std::string>(),d.at("value")).second,"Duplicate author component definition");}
  for(const auto&r:data.value("replacementStrings",Json::array())){int index=parameter(r.at("key").get<std::string>());if(index>=0)p->replacements[(unsigned)index]=r.at("value").get<std::vector<std::string>>();}
  for(const auto&tab:data.at("tabs")){need(p->pages.size()<64,"Too many author skin pages");Page page;page.name=tab.at("tabName").get<std::string>();
   p->definition(page,tab.at("componentDefinition"),0,0,-1,{},0);need(page.w>0&&page.h>0,"Author page has no bounds");
   for(const auto&w:page.widgets)if(w.parameter>=0&&(w.kind==Widget::Knob||w.kind==Widget::Button)&&std::find(page.controls.begin(),page.controls.end(),(unsigned)w.parameter)==page.controls.end())page.controls.push_back((unsigned)w.parameter);
   p->pages.push_back(std::move(page));}
  need(!p->pages.empty(),"Author skin has no pages");
  std::ifstream qlinks(root+"/Plugin Skins/Q-Links.json");
  if(qlinks){auto q=read_json(root+"/Plugin Skins/Q-Links.json");
   for(const auto&map:q.value("Screen Mode Q-Links",Json::object()).value("map",Json::array())){
    unsigned tab=map.value("Tab",0u);if(!tab||tab>p->pages.size())continue;std::vector<unsigned>controls;
    auto links=map.at("Q-Links");for(unsigned i=1;i<=16;++i){int value=links.value("Q-Link "+std::to_string(i),-1);need(value<0||(unsigned)value<parameters,"Author Q-Link is outside plugin");controls.push_back(value<0?UINT32_MAX:(unsigned)value);}p->pages[tab-1].controls=std::move(controls);
   }}
  /* The Sample's three pots use the author's explicit knobs/shiftKnobs.
   * Full-size MPC Q-Links contain empty positions in a 4x4 grid; retain their
   * other parameters as compact additional banks, without empty grid cells. */
  std::ifstream manifest(root+"/plugin.json");
  if(manifest){auto metadata=read_json(root+"/plugin.json");std::vector<unsigned>primary(6,UINT32_MAX);bool mapped=false;
   for(unsigned shift=0;shift<2;++shift){auto knobs=metadata.value(shift?"shiftKnobs":"knobs",Json::array());
    for(unsigned i=0;i<std::min(3u,(unsigned)knobs.size());++i){int index=knobs[i].value("parameter",-1);need(index<0||(unsigned)index<parameters,"Author Sample knob is outside plugin");
     if(index>=0){primary[shift*3+i]=(unsigned)index;mapped=true;}}}
   for(unsigned tab=0;tab<p->pages.size();++tab){auto&page=p->pages[tab];std::vector<unsigned>all;
    if(mapped&&tab==0)all=primary;
    for(unsigned i:page.controls)if(i!=UINT32_MAX&&std::find(all.begin(),all.end(),i)==all.end())all.push_back(i);
    page.controls=std::move(all);
   }
  }
  /* Keep every parameter reachable from the main editor even when the author
   * omitted it from Q-Links or the visible widgets. Preserve initial bindings. */
  for(unsigned index=0;index<parameters;++index){bool mapped=false;
   for(const auto&page:p->pages)if(std::find(page.controls.begin(),page.controls.end(),index)!=page.controls.end()){mapped=true;break;}
   if(!mapped)p->pages.back().controls.push_back(index);
  }
  for(const auto&page:p->pages)for(const auto&w:page.widgets)if(w.kind==Widget::Button&&w.parameter>=0){
   unsigned index=(unsigned)w.parameter,steps=std::max(2u,w.buttons);auto old=std::find_if(p->buttons.begin(),p->buttons.end(),[&](const std::pair<unsigned,unsigned>&v){return v.first==index;});
   if(old==p->buttons.end())p->buttons.emplace_back(index,steps);else old->second=std::max(old->second,steps);
  }
  error.clear();return std::unique_ptr<Skin>(new Skin(std::move(p)));
 }catch(const std::exception&e){error=e.what();return nullptr;}catch(...){error="Cannot read author skin";return nullptr;}
}
unsigned Skin::page_count()const noexcept{return (unsigned)p_->pages.size();}
const char*Skin::page_name(unsigned i)const noexcept{return i<p_->pages.size()?p_->pages[i].name.c_str():"";}
unsigned Skin::control_banks(unsigned page)const noexcept{return page<p_->pages.size()?std::max(1u,((unsigned)p_->pages[page].controls.size()+5)/6):0;}
void Skin::controls(unsigned page,unsigned bank,bool shifted,unsigned out[3])const noexcept{
 if(!out)return;
 for(unsigned i=0;i<3;++i){unsigned at=bank*6+(shifted?3:0)+i;out[i]=page<p_->pages.size()&&at<p_->pages[page].controls.size()?p_->pages[page].controls[at]:UINT32_MAX;}
}
const std::vector<std::string>&Skin::images()const noexcept{return p_->images;}
unsigned Skin::button_count()const noexcept{return (unsigned)p_->buttons.size();}
bool Skin::button(unsigned pos,unsigned*index,unsigned*steps)const noexcept{
 if(pos>=p_->buttons.size()||!index||!steps)return false;*index=p_->buttons[pos].first;*steps=p_->buttons[pos].second;return true;
}
bool Skin::value_text(unsigned index,float value,char*out,unsigned capacity)const noexcept{
 if(!out||!capacity||!std::isfinite(value))return false;
 auto found=p_->replacements.find(index);if(found==p_->replacements.end()||found->second.empty())return false;
 value=std::max(0.f,std::min(1.f,value));const auto&choices=found->second;
 std::snprintf(out,capacity,"%s",choices[(unsigned)std::lround(value*(choices.size()-1))].c_str());return true;
}
void Skin::draw(unsigned index,const float*values,unsigned count,const SkinPainter&paint,float x,float y,float width,float height,int focused)const noexcept{
 if(index>=p_->pages.size()||!values||count!=p_->parameters||width<=0||height<=0)return;
 const auto&page=p_->pages[index];float scale=std::min(width/page.w,height/page.h),left=x+(width-page.w*scale)*.5f,top=y+(height-page.h*scale)*.5f;
 for(const auto&w:page.widgets){
  if((w.only_focus||w.kind==Widget::Focus)&&w.parameter!=focused)continue;
  float v=w.parameter>=0?values[w.parameter]:0;v=std::isfinite(v)?std::max(0.f,std::min(1.f,v)):0;
  float dx=left+w.x*scale,dy=top+w.y*scale,dw=w.w*scale,dh=w.h*scale;
  if(w.kind==Widget::Image||w.kind==Widget::Knob||w.kind==Widget::Button){
   const std::string*image=&w.image;unsigned frame=0;
   if(w.kind==Widget::Knob){
    auto choices=p_->replacements.find((unsigned)w.parameter);
    if(choices!=p_->replacements.end()&&choices->second.size()>2){float steps=(float)(choices->second.size()-1);v=std::round(v*steps)/steps;}
    frame=(unsigned)std::lround((w.invert?1-v:v)*(w.frames-1));
   }
   if(w.kind==Widget::Button){bool on=w.buttons==1?v>=.5f:(unsigned)std::lround(v*(w.buttons-1))==w.button;if(!on)image=&w.off;}
   if(paint.image&&!image->empty())paint.image(paint.user,image->c_str(),dx,dy,dw,dh,frame,w.frames);
  }else if(w.kind==Widget::Label&&paint.text){
   char text[256]{};const char*label=w.text.c_str();
   if(w.value&&w.parameter>=0){auto replacement=p_->replacements.find((unsigned)w.parameter);
    if(replacement!=p_->replacements.end()&&!replacement->second.empty())label=replacement->second[(unsigned)std::lround(v*(replacement->second.size()-1))].c_str();
    else {if(!paint.value_text||!paint.value_text(paint.user,(unsigned)w.parameter,v,text,sizeof(text)))std::snprintf(text,sizeof(text),"%.0f%%",v*100);label=text;}}
   paint.text(paint.user,label,dx,dy,dw,dh,w.font*scale,w.colour,w.center);
  }else if(paint.rect){
   if(w.kind==Widget::Focus){paint.rect(paint.user,dx,dy,dw,1,w.colour);paint.rect(paint.user,dx,dy+dh-1,dw,1,w.colour);paint.rect(paint.user,dx,dy,1,dh,w.colour);paint.rect(paint.user,dx+dw-1,dy,1,dh,w.colour);}
   else if(w.colour>>24)paint.rect(paint.user,dx,dy,dw,dh,w.colour);
  }
 }
}
}
