#ifndef AM_EXTERNAL_PLUGIN_SKIN_H
#define AM_EXTERNAL_PLUGIN_SKIN_H
#include <memory>
#include <string>
#include <vector>
#include <cstdint>
namespace am_external {
struct SkinPainter {
 void*user=nullptr;
 void(*rect)(void*,float,float,float,float,uint32_t)=nullptr;
 // image, destination bounds, filmstrip frame and total frames (vertical).
 void(*image)(void*,const char*,float,float,float,float,unsigned,unsigned)=nullptr;
 void(*text)(void*,const char*,float,float,float,float,float,uint32_t,bool)=nullptr;
 bool(*value_text)(void*,unsigned,float,char*,unsigned)=nullptr;
};
/* Author MPC TUI.json, local component definitions, images/filmstrips,
 * parameter handles, replacement strings and Q-Links. Data only: no scripts.
 * All file I/O and allocations happen at load; draw uses prepared widgets.
 * Coordinates are scaled from the author's layout to the host's viewport. */
class Skin {
public:
 static std::unique_ptr<Skin>load(const std::string&package,unsigned parameters,std::string&error) noexcept;
 ~Skin();
 unsigned page_count()const noexcept;
 const char*page_name(unsigned)const noexcept;
 void controls(unsigned page,unsigned bank,bool shifted,unsigned indices[3])const noexcept;
 unsigned control_banks(unsigned page)const noexcept;
 bool value_text(unsigned parameter,float value,char*,unsigned)const noexcept;
 unsigned button_count()const noexcept;
 bool button(unsigned position,unsigned*parameter,unsigned*steps)const noexcept;
 const std::vector<std::string>&images()const noexcept;
 void draw(unsigned page,const float*values,unsigned count,const SkinPainter&,
           float x,float y,float width,float height,int focused=-1)const noexcept;
private:
 struct Impl;std::unique_ptr<Impl>p_;
 explicit Skin(std::unique_ptr<Impl>);
};
}
#endif
