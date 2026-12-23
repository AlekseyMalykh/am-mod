#ifndef AM_EXTERNAL_PLUGIN_UI_H
#define AM_EXTERNAL_PLUGIN_UI_H
#include "resample_view.h"
#ifdef __cplusplus
extern "C" {
#endif
void am_external_image_init(uintptr_t) __attribute__((weak));
int am_external_ui_draw(uint64_t,const struct resample_painter*,uint64_t,int) __attribute__((weak));
int am_external_ui_controls(uint64_t,int,unsigned[3]) __attribute__((weak));
int am_external_ui_page_info(uint64_t,unsigned*,unsigned*) __attribute__((weak)); /* 1-based current/total knob pages */
int am_external_ui_value_text(uint64_t,unsigned,char*,unsigned) __attribute__((weak));
enum am_external_button_kind {AM_EXTERNAL_TOGGLE,AM_EXTERNAL_TRIGGER,AM_EXTERNAL_MOMENTARY};
struct am_external_button {
 unsigned parameter,steps,kind,enabled,release_held;
 float value;
 char name[48],text[48];
};
unsigned am_external_ui_button_count(uint64_t) __attribute__((weak));
int am_external_ui_button_info(uint64_t,unsigned,struct am_external_button*) __attribute__((weak));
int am_external_ui_button_parameter(uint64_t,unsigned,struct am_external_button*) __attribute__((weak));
int am_external_ui_buttons_draw(uint64_t,const struct resample_painter*,unsigned,unsigned) __attribute__((weak));
int am_external_ui_step(uint64_t,int,int) __attribute__((weak));
int am_external_ui_step_shift(uint64_t,int,int,int) __attribute__((weak));
void am_external_ui_toggle(uint64_t) __attribute__((weak));
const char*am_external_ui_error(void) __attribute__((weak));
uint64_t am_external_ui_generation(void) __attribute__((weak));
int am_external_ui_author_mode(uint64_t) __attribute__((weak));
#ifdef __cplusplus
}
#include <vector>
#include <string>
namespace am_external {
struct UiBitmap {unsigned width=0,height=0;std::vector<uint32_t>pixels;};
bool image_load(const char*,UiBitmap&,std::string&);
bool image_draw(void*,const uint32_t*,unsigned,unsigned,int);
const char*image_error();
}
#endif
#endif
