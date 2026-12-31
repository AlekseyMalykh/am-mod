#define PHONE_RGB_TEST 1
#define MPC_MIXER_LIVE 1
#define MPC_MIXER_ARRANGE_STOP_TEST 1
#include "src/phone_native.c"
#include "src/fx_catalog.h"
#include <assert.h>
#include <unistd.h>
#ifdef MPC_PLUGIN_BUTTON_ROUTES_TEST
static float fixture_plugin_value;
static unsigned fixture_plugin_down,fixture_plugin_up;
int am_external_snapshot_valid(uint64_t key){return key==42;}
uint32_t am_external_snapshot_id(uint64_t key){return key==42?0x58000001:0;}
unsigned am_external_ui_button_count(uint64_t key){return key==42?2:0;}
int am_external_ui_button_info(uint64_t key,unsigned position,struct am_external_button*out){
 if(key!=42||position>1)return 0;
 *out=(struct am_external_button){.parameter=position,.steps=2,.kind=position?AM_EXTERNAL_MOMENTARY:AM_EXTERNAL_TOGGLE,.enabled=1,.value=fixture_plugin_value};
 snprintf(out->name,sizeof out->name,"%s",position?"Gate":"Power");snprintf(out->text,sizeof out->text,"%s",position?"Hold":"On/Off");return 1;
}
int am_external_stage_set(struct fx_stage*stage,unsigned index,float value){(void)index;if(stage->external_state!=42)return 0;fixture_plugin_value=value;return 1;}
int am_external_fx_button(uint64_t key,unsigned index,unsigned kind,int down){(void)kind;if(key!=42||index!=1)return 0;if(down)++fixture_plugin_down;else ++fixture_plugin_up;return 1;}
int am_external_fx_button_set(uint64_t key,unsigned index,float value){(void)index;(void)value;return key==42;}
#endif

struct mixer_session { struct mixer_control *control; };
struct mixer_control *mixer_session_control(struct mixer_session *s) { return s ? s->control : NULL; }
int mixer_session_status(const struct mixer_session *s) { return s ? 1 : -2; }
void mixer_session_flush_fx(struct mixer_session *s) { (void)s; }
unsigned step_native_transport_state(void){return 0;}
static unsigned fixture_fx_mode;
unsigned music_fx_mode_active(void){return fixture_fx_mode;}
unsigned music_text_input(void) { return 0; }
void mixer_session_ui_tick(struct mixer_session *s) { (void)s; }
static unsigned sample_repaints;
void note_native_repaint_sample(void) {++sample_repaints;}
void note_native_repaint_sample_region(unsigned x,unsigned y,unsigned w,unsigned h)
{ assert(!x && !y && w==320 && h==198); }
static unsigned fixture_surface; /* 0 Sample, 1 Seq, 3 other */
int note_native_sample_visible(void) { return fixture_surface==0; }
int note_native_sample_shown(void) { return 1; }
int music_ui_sequence_visible(void) { return fixture_surface==1; }
static unsigned sequence_repaints;
void music_ui_sequence_repaint(void){++sequence_repaints;}
int music_ui_pad_settings_visible(void){return 0;}
void sample_tuner_request(void) {}
#ifdef MPC_SAMPLE_LIVE_TUNER
static unsigned orig_pad=4,orig_state,orig_writes;
static int orig_value=-1;
int sample_tuner_original(void){orig_state=1;return 1;}
unsigned sample_tuner_info(float*hz,unsigned*pad,char*name,unsigned size){
    *hz=220;*pad=4;snprintf(name,size,"Bass");return orig_state;
}
int sample_live_tuner_info(float*hz,unsigned*pad){*hz=329.63f;*pad=4;return 1;}
void sample_live_tuner_key_session(unsigned session){(void)session;}
void sample_live_tuner_target(uintptr_t program,unsigned pad){(void)program;(void)pad;}
void *note_native_context(void){return NULL;}
int note_native_pad_index(unsigned*pad){*pad=orig_pad;return 1;}
int note_native_current(char*name,size_t n){snprintf(name,n,"Bass");return 1;}
int music_set_sample(const char*name,int field,int value){
    assert(!strcmp(name,"Bass")&&field==MUSIC_ROOT);orig_value=value;++orig_writes;return 1;
}
#endif
static unsigned fixture_workflow_blocks;
int workflow_blocks_sample_controls(void) { return fixture_workflow_blocks; }
int note_native_active(void) { return 0; }
unsigned music_hide_play_cursor(void){return 0;}
int music_pad_lighting_mode(void) { return 1; }
int music_pad_colour(unsigned pad) { return (int)(pad%16); }
uint32_t music_user_rgb(unsigned raw) { return 0x102030u+raw; }
uint32_t music_service_rgb(unsigned role) { (void)role; return 0xffffffu; }
uint32_t music_led_correct(uint32_t rgb) { return rgb; }
uint32_t music_relation_rgb(unsigned role) { (void)role; return 0xffffffu; }
int music_ui_active(void) { return 0; }
static uint64_t fixture_palette_ticket;
uint64_t music_ui_palette_ticket(void) { return fixture_palette_ticket; }
static unsigned fixture_knob_fx;
int music_ui_knob_fx_active(void) { return fixture_knob_fx; }
static unsigned fixture_levels,fixture_levels_mode;
int music_lighting_levels_state(unsigned *e,unsigned *m,unsigned *o)
{ *e=fixture_levels;*m=fixture_levels_mode;*o=3;return 1; }
static unsigned fixture_step_active,fixture_step_owned=~0u;
int step_native_quick_available(void){return fixture_step_active&&fixture_step_owned==0;}
void step_native_quick_repaint(void){}
int step_native_active(void) { return fixture_step_active!=0; }
int step_native_browser_bank(int bank) { static int current=5;if(bank>=0)current=bank;return current; }
int mixer_live_native_binding(struct mixer_native_binding *binding)
{ memset(binding,0,sizeof(*binding));binding->epoch=1;binding->program=(void*)0x2000;return 1; }
static unsigned fixture_workflow_visible;
int workflow_active(void) { return fixture_workflow_visible; }
static unsigned fixture_seq_variant,fixture_seq_toggles;
int seq_mutes_variant(void){return fixture_seq_variant;}
void seq_mutes_set_variant(int on){fixture_seq_variant=!!on;}
static int fixture_sequence_index;
static uint64_t fixture_sequence_mutes[2];
int seq_mutes_current(void){return fixture_sequence_index;}
int music_sequence_mutes_get(unsigned sequence,uint64_t out[2]){
    out[0]=sequence==0?fixture_sequence_mutes[0]:0;out[1]=sequence==0?fixture_sequence_mutes[1]:0;
    return (out[0]|out[1])!=0;
}
int seq_mutes_clear(void){return 1;}
int seq_mutes_toggle(unsigned bank,unsigned pad){assert(bank==5&&pad==3);++fixture_seq_toggles;return 1;}
int seq_mutes_pad_state(unsigned bank,unsigned pad){(void)bank;(void)pad;return 0;}
int music_ui_exit_saving(void) { return 0; }
int music_ui_transfer_light(unsigned p,uint64_t*l) { (void)p;(void)l;return 0; }
int note_native_owns(unsigned c) { (void)c; return 0; }
static unsigned fixture_music_cc=~0u,fixture_step_cc=~0u;
int music_ui_owns(unsigned c) { return c==fixture_music_cc; }
int step_native_owns(unsigned c) { return c==fixture_step_cc; }
static unsigned fixture_music_owned=~0u;
int music_ui_button_owns(unsigned c) { return c==fixture_music_owned; }
int step_native_button_owns(unsigned c) { return c==fixture_step_owned; }
int workflow_owns(unsigned k,unsigned c) { (void)k; (void)c; return 0; }
int workflow_button(void *e,uint64_t t) { (void)e; (void)t; return 0; }
uint64_t step_native_ticket(void) { return 1; }
uint64_t workflow_ticket(void) { return 1; }
int step_native_pad_route(uint64_t t) { (void)t; return 0; }
void step_native_queue_fault(void) {}
void workflow_fault(void) {}
void note_native_button_requested(unsigned c,unsigned d) { (void)c; (void)d; }
static unsigned fixture_repeat_held,fixture_repeat_rate=240;
void music_ui_requested(unsigned c,unsigned d){if(c==0x0b)fixture_repeat_held=d;}
int music_ui_repeat_held(void){return fixture_repeat_held!=0;}
int music_ui_memory_gate(unsigned code,unsigned down){(void)code;(void)down;return 0;}
static unsigned fixture_repeat_host;
#include "src/repeat_gesture.h"
static unsigned fixture_repeat_real;
static uint64_t fixture_repeat_state,fixture_repeat_now;
void music_ui_repeat_host_cancel(void){fixture_repeat_host=fixture_repeat_held=0;fixture_repeat_state=0;}
void music_ui_repeat_host_requested(unsigned down){
 if(fixture_repeat_real){fixture_repeat_state=am_repeat_gesture_edge(fixture_repeat_state,down,fixture_repeat_now);fixture_repeat_host=fixture_repeat_state&1u;}
 else fixture_repeat_host=down;
 fixture_repeat_held=fixture_repeat_host;
}
int music_ui_repeat_host_owned(void){return fixture_repeat_host!=0;}
int music_ui_repeat_button(unsigned code,int down){
 static unsigned owned;int col=am_repeat_button_column(code);unsigned bit=col>=0?1u<<col:0;if(!bit)return 0;
 if(!down){int result=(owned&bit)!=0;owned&=~bit;return result;}if(!fixture_repeat_held)return 0;
 owned|=bit;music_ui_repeat_pick(am_repeat_toolbar_choice((unsigned)col,atomic_load(&native_shift_requested)!=0));return 1;
}
int music_ui_repeat_button_at(unsigned code,int down,int held,unsigned shift){
 unsigned saved=fixture_repeat_held,old=atomic_load(&native_shift_requested);fixture_repeat_held=held;atomic_store(&native_shift_requested,shift);
 int result=music_ui_repeat_button(code,down);fixture_repeat_held=saved;atomic_store(&native_shift_requested,old);return result;
}
unsigned music_ui_repeat_ticks(void){return fixture_repeat_rate;}
int music_ui_repeat_pick(unsigned index){static const unsigned ticks[]={960,480,320,240,160,120,80};assert(index<7);fixture_repeat_rate=ticks[index];return 1;}
static unsigned fixture_chords,fixture_chord_calls;
int chords_active(void){return fixture_chords!=0;}
unsigned chords_scope(void){return 1;}
int chords_ui_enable(int enabled){fixture_chords=enabled!=0;++fixture_chord_calls;return 1;}
static unsigned fixture_synth_ons,fixture_synth_offs;
void am_synth_note(unsigned note,unsigned velocity,int down){(void)note;(void)velocity;if(down)++fixture_synth_ons;else ++fixture_synth_offs;}
static unsigned fixture_sound_held;
void step_native_requested(unsigned c,unsigned d) { if(c==0x0c)fixture_sound_held=d; }

static unsigned arrange_test_running, arrange_test_owned, arrange_test_stops, arrange_test_releases;
static unsigned arrange_test_layout_owned;
static unsigned arrange_test_record_route,arrange_test_record_down,arrange_test_record_up;
int song_ui_owns(unsigned kind,unsigned code,int shift,int down){
    (void)shift;
    assert(kind==PHONE_BUTTON);
    if(code==0x28||code==0x4b)return (int)arrange_test_layout_owned;
    if(code==0x50)return down?(int)arrange_test_record_route:arrange_test_record_down!=arrange_test_record_up;
    assert(code==0x51);
    return down ? (int)arrange_test_running : (int)arrange_test_owned;
}
uint64_t song_ui_ticket(void){return 73;}
int song_ui_button_ticket(void *event,int shift,uint64_t ticket){
    (void)shift;
    assert(ticket==73);
    if(FIELD(event,8,unsigned char)==0x50){
        if(FIELD(event,9,unsigned char))++arrange_test_record_down;
        else ++arrange_test_record_up;
        return 1;
    }
    assert(FIELD(event,8,unsigned char)==0x51);
    if(FIELD(event,9,unsigned char)){
        assert(arrange_test_running&&!arrange_test_owned);
        arrange_test_running=0;arrange_test_owned=1;++arrange_test_stops;
    }else{
        assert(arrange_test_owned);
        arrange_test_owned=0;++arrange_test_releases;
    }
    return 1;
}
static unsigned stock_down[112],stock_up[112],stock_pad[2],stock_cc;
static unsigned bank_led[128];
static void receive_bank_light(void *sender,unsigned value,unsigned code)
{
    assert(sender==(void*)0x4000&&code<128);
    bank_led[code]=value;
}
static unsigned continue_play_checked,start_play_checked;
static void receive_button(void *e)
{
    unsigned code=FIELD(e,8,unsigned char);
    if(continue_play_checked&&code==0x52&&FIELD(e,9,unsigned char))assert(atomic_load(&native_buttons_down[0x31]));
    if(start_play_checked&&code==0x52&&FIELD(e,9,unsigned char))assert(!atomic_load(&native_buttons_down[0x31]));
    if (FIELD(e,9,unsigned char)) ++stock_down[code];
    else ++stock_up[code];
}
static void receive_pad(void *e)
{
    unsigned p=FIELD(e,8,unsigned char);assert(p==8||p==7||p==11);
    unsigned down=FIELD(e,16,unsigned char);
    assert(down<2);
    if(down) assert(atomic_load(&native_buttons_down[0x31])||atomic_load(&mixer_quick_route));
    ++stock_pad[down];
}
static void receive_cc(void *e) { (void)e; ++stock_cc; }
static int modal_open;
static uintptr_t modal_vptr;
static void *top_modal(int i) { assert(!i); return modal_open?&modal_vptr:NULL; }
static int midi_down(void *e,int z) { assert(!z); return FIELD(e,0,unsigned char)==1; }
static int midi_up(void *e,int one) { assert(one==1); return FIELD(e,0,unsigned char)==0; }
static void stub(uintptr_t offset,void *fn)
{
    uint32_t code[]={0x58000050,0xd61f0200};
    memcpy((void*)(base+offset),code,8);
    memcpy((void*)(base+offset+8),&fn,8);
}
static unsigned performance_screen_changes;
static void receive_screen(void *manager,int id)
{
    if(id!=PERFORMANCE_FLEX)FIELD(manager,128,unsigned)=(unsigned)id;
    FIELD(manager,216,unsigned)=id==PERFORMANCE_FLEX?PERFORMANCE_FLEX:PERFORMANCE_NO_POPUP;
    ++performance_screen_changes;
}
static int submit(void *u,const struct mixer_project *p,uint64_t old,uint64_t *next)
{ (void)u; (void)p; *next=old+1; return 1; }
static void pad(unsigned number,int down)
{
    _Alignas(8) unsigned char e[40]={0};
    e[8]=number;
    e[16]=down;
    FIELD(e,32,int)=3;
    pad_event(e);
}
static void button(unsigned code,int down)
{
    _Alignas(8) unsigned char e[16]={0};
    e[8]=code;
    e[9]=down;
    buttons(e);
}
static void drain(void)
{
    struct phone_event e;
    while(phone_events_pop(&e)) {
        if(e.kind==PHONE_REPEAT_BUTTON){repeat_buttons_ui_at(e.native,1,e.down);continue;}
        if(mixer_dispatch(&e)) continue;
        if(e.kind==PHONE_BUTTON){
            forward_buttons(e.native);
            if(e.native[8]==0x31&&mixer_ui_session){
                struct mixer_control*c=mixer_session_control(mixer_ui_session);
                mixer_input_button(c,0x31,atomic_load(&native_buttons_down[0x31]),mixer_control_ticket(c));
            }
        }
    }
}
int main(void)
{
    void *image=mmap(NULL,0x7500000,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(image!=MAP_FAILED);
    base=(uintptr_t)image;
    stub(phone_hooks[H_BUTTONS].trampoline,receive_button);
    stub(phone_hooks[H_CONTROLLER].trampoline,receive_cc);
    stub(phone_hooks[H_PAD].trampoline,receive_pad);
    stub(0x10f87a0,top_modal);
    stub(0xddfed0,midi_down);
    stub(0xddff20,midi_up);
    __builtin___clear_cache(image,(char*)image+0x7500000);
    for(unsigned physical=0;physical<2;++physical){
        atomic_store(&native_buttons_down[0x31],physical);atomic_store(&native_shift_requested,physical);
        unsigned before=stock_down[0x52];continue_play_checked=1;phone_native_play_continue();continue_play_checked=0;
        assert(stock_down[0x52]==before+1&&atomic_load(&native_buttons_down[0x31])==physical&&atomic_load(&native_shift_requested)==physical);
    }
    for(unsigned physical=0;physical<2;++physical){
        atomic_store(&native_buttons_down[0x31],physical);atomic_store(&native_shift_requested,physical);atomic_store(&gesture_released[0x31],1);
        unsigned before=stock_down[0x52];start_play_checked=1;phone_native_play_from_start();start_play_checked=0;
        assert(stock_down[0x52]==before+1&&atomic_load(&native_buttons_down[0x31])==physical&&atomic_load(&native_shift_requested)==physical&&atomic_load(&gesture_released[0x31])==1);
        atomic_store(&gesture_released[0x31],0);
    }
    atomic_store(&native_buttons_down[0x31],0);atomic_store(&native_shift_requested,0);

    /* Exercise the real button producer, including an undrained UI FIFO:
     * Stop release must immediately end the tuner chord. */
    button(0x51,1);button(0x51,0);button(0x4b,1);
    assert(!atomic_load(&tuner_win));button(0x4b,0);drain();
    assert(stock_down[0x4b]==1&&stock_up[0x4b]==1);
    button(0x51,1);button(0x4b,1);
    assert(atomic_load(&tuner_win));button(0x4b,0);
    assert(!atomic_load(&tuner_eat[0x4b]));
    button(0x51,0);drain();assert(!atomic_load(&stop_requested));
    button(0x4b,1);button(0x4b,0);assert(atomic_load(&tuner_win));
    button(0x6f,1);button(0x6f,0);assert(atomic_load(&tuner_win));
#ifdef MPC_SAMPLE_LIVE_TUNER
    button(0x0e,1);button(0x0e,0);tuner_tick();assert(orig_state==1&&!orig_writes);
    orig_state=2;tuner_tick();assert(orig_writes==1&&orig_value==9);
    button(0x0e,1);button(0x0e,0);tuner_tick();orig_pad=5;orig_state=2;tuner_tick();
    assert(orig_writes==1);orig_pad=4;
    button(0x0e,1);button(0x0e,0);tuner_tick();orig_state=3;tuner_tick();assert(orig_writes==1);
    puts("PASS Original note: source A3, live E4, no write after pad change or missing pitch");
    button(0x0d,1);button(0x0d,0);unsigned key_session_test=atomic_load(&tuner_key_mode);assert(key_session_test);
    button(0x0e,1);button(0x0e,0);assert(atomic_load(&tuner_key_mode)!=key_session_test);
    button(0x0d,1);button(0x0d,0);assert(!atomic_load(&tuner_key_mode));
#endif
    button(0x0c,1);button(0x0c,0);assert(!atomic_load(&tuner_win));
    button(0x4b,1);button(0x4b,0);drain();
    assert(stock_down[0x4b]==2&&stock_up[0x4b]==2);
    memset(stock_down,0,sizeof stock_down);memset(stock_up,0,sizeof stock_up);
    puts("PASS Stop release immediately ends Stop+Chop tuner gesture; sequential Chop stays native, held chord opens and paired releases/close work with queued input");

    _Alignas(8) unsigned char confirm[16]={0};confirm[8]=0x0e;confirm[9]=1;
    assert(!step_confirm_to_native(confirm,4));
    modal_open=1;assert(step_confirm_to_native(confirm,4)&&stock_down[0x0e]==1);
    modal_open=0;confirm[9]=0;
    assert(step_confirm_to_native(confirm,0)&&stock_up[0x0e]==1);
    assert(!step_confirm_to_native(confirm,0));
    step_confirm_deadline=now_ms()+350;
    atomic_store(&step_confirm_waiting,1);
    confirm[9]=1;assert(step_confirm_to_native(confirm,4));
    confirm[9]=0;assert(step_confirm_to_native(confirm,4));
    assert(stock_down[0x0e]==1&&stock_up[0x0e]==1);
    modal_open=1;step_confirm_tick();modal_open=0;
    assert(stock_down[0x0e]==2&&stock_up[0x0e]==2);

    /* Events Erase+pad: real QuestionScreen after the shortcut timeout.
     * B3 confirms, B1 cancels; each release keeps its original owner. */
    unsigned b1_down_before=stock_down[0x0c],b1_up_before=stock_up[0x0c];
    unsigned b3_down_before=stock_down[0x0e],b3_up_before=stock_up[0x0e];
    fixture_step_active=1;modal_open=1;modal_vptr=base+0x6e1fe48;
    for(unsigned code=0x0c;code<=0x0e;code+=2){
        unsigned downs=stock_down[code],ups=stock_up[code];
        confirm[8]=(unsigned char)code;confirm[9]=1;
        assert(step_question_to_native(confirm,0));
        assert(step_question_to_native(confirm,0)&&stock_down[code]==downs+1);
        modal_open=0;fixture_step_active=0;confirm[9]=0;
        assert(step_question_to_native(confirm,0)&&stock_up[code]==ups+1);
        assert(!step_question_to_native(confirm,0));
        fixture_step_active=1;modal_open=1;
    }
    confirm[9]=1;modal_vptr=base+0x6e1fe40;
    assert(!step_question_to_native(confirm,4));
    modal_vptr=base+0x6e1fe48;atomic_store(&naming_active,1);
    assert(!step_question_to_native(confirm,4));atomic_store(&naming_active,0);
    fixture_step_active=0;assert(!step_question_to_native(confirm,0));
    /* The early Step/modal queue must publish B1 hold on both edges,
     * so pads arriving before the UI drain can select a sound. */
    fixture_step_active=1;fixture_step_owned=0x0c;
    button(0x0c,1);assert(fixture_sound_held);
    button(0x0c,0);assert(!fixture_sound_held);
    unsigned sound_edges=0;struct phone_event sound_event;
    while(phone_events_pop(&sound_event)){
        assert(sound_event.kind==PHONE_BUTTON&&sound_event.native[8]==0x0c);
        ++sound_edges;
    }
    assert(sound_edges==2);
    fixture_step_active=1;fixture_step_owned=0x0e;
    unsigned queued_down=stock_down[0x0e],queued_up=stock_up[0x0e];
    button(0x0e,1);button(0x0e,1);button(0x0e,0);
    assert(stock_down[0x0e]==queued_down&&stock_up[0x0e]==queued_up);
    struct phone_event question_event;unsigned question_edges=0;
    while(phone_events_pop(&question_event)){
        assert(question_event.kind==PHONE_BUTTON&&step_question_to_native(question_event.native,question_event.pad));
        ++question_edges;
    }
    assert(question_edges==3&&stock_down[0x0e]==queued_down+1&&stock_up[0x0e]==queued_up+1);
    fixture_step_active=0;fixture_step_owned=~0u;
    /* A real QuestionScreen blocks its Events parent: Step active/route
     * disappear before the user presses B3, often long after 350 ms. */
    modal_open=1;modal_vptr=base+0x6e1fe48;
    for(unsigned code=0x0c;code<=0x0e;code+=2){
        atomic_store(&step_confirm_waiting,1);step_confirm_deadline=now_ms();
        step_confirm_tick();assert(atomic_load(&step_confirm_waiting));
        unsigned downs=stock_down[code],ups=stock_up[code];
        button(code,1);button(code,0);
        assert(stock_down[code]==downs&&stock_up[code]==ups);
        unsigned edges=0;
        while(phone_events_pop(&question_event)){
            assert(question_event.kind==PHONE_BUTTON&&step_question_to_native(question_event.native,0));++edges;
        }
        assert(edges==2&&stock_down[code]==downs+1&&stock_up[code]==ups+1);
        assert(!atomic_load(&step_confirm_waiting)&&!atomic_load(&step_question_pairs));
    }
    atomic_store(&step_confirm_waiting,1);step_confirm_deadline=now_ms();
    modal_open=0;step_confirm_tick();assert(!atomic_load(&step_confirm_waiting));
    modal_open=0;
    stock_down[0x0c]=b1_down_before;stock_up[0x0c]=b1_up_before;
    stock_down[0x0e]=b3_down_before;stock_up[0x0e]=b3_up_before;
    puts("PASS Events Erase+pad QuestionScreen: single B3/B1, duplicate DOWN suppressed, paired UP after modal and Step close, other modal/naming isolation");


    struct mixer_project project;
    mixer_defaults(&project);
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_session session={mixer_control_create(&ops,48000)};
    assert(session.control && mixer_control_confirm(session.control,&project,1,1));
    mixer_ui_session=&session;
    mixer_binding=1;
    mixer_entry_init(&mixer_entry,500);
    mixer_publish_route();
    native_bank_light=receive_bank_light;
    mixer_bank_lights_tracks(0x81);
    mixer_bank_light((void*)0x4000,1,BANK_LED_FIRST+5);
    assert(bank_led[BANK_LED_FIRST]&&bank_led[BANK_LED_FIRST+7]&&!bank_led[BANK_LED_FIRST+5]);
    mixer_bank_lights_tracks(-1);
    for(unsigned i=0;i<BANK_LED_COUNT;++i)
        mixer_bank_light((void*)0x4000,i==5,BANK_LED_FIRST+i);
    assert(bank_led[BANK_LED_FIRST+5]==1);

    /* A lone PAD FX is held back only briefly, then reaches the native app
     * unchanged (released early, or after the combo window). */
    button(1,1);assert(!stock_down[1]);button(1,0);assert(stock_down[1]==1&&stock_up[1]==1);
    button(0,1);assert(!stock_down[0]);usleep(300000);mixer_tick_ui();assert(stock_down[0]==1);
    button(0,0);assert(stock_up[0]==1);
    /* PAD FX + KNOB FX opens the Mixer; neither press nor release is native. */
    button(1,1);button(0,1);button(1,0);button(0,0);drain();
    assert(mixer_control_active(session.control)&&stock_down[1]==1&&stock_up[1]==1&&stock_down[0]==1&&stock_up[0]==1);
    for(unsigned shifted=0;shifted<2;++shifted){
        button(0x31,(int)shifted);
        const unsigned blocked[]={0x4a,0x4b,0x28};
        for(unsigned i=0;i<3;++i){unsigned code=blocked[i];
            unsigned before_down=stock_down[code],before_up=stock_up[code];
            button(code,1);button(code,0);drain();
            assert(stock_down[code]==before_down&&stock_up[code]==before_up&&!atomic_load(&tuner_win));
        }
    }
    button(0x31,0);drain();
    uint64_t before_route=atomic_load(&mixer_route);
    button(0x4a,1);atomic_store(&mixer_route,0);button(0x4a,0);
    unsigned before_loop=stock_down[0x4a];button(0x4a,1);button(0x4a,0);drain();assert(stock_down[0x4a]==before_loop+1);
    atomic_store(&mixer_route,before_route);
    puts("PASS Mixer blocks Loop/Reverse, Chop/Note On and 16 Levels in both Shift layers; swallowed releases survive exit and normal Loop works outside");

    assert(bank_led[BANK_LED_FIRST]==1&&!bank_led[BANK_LED_FIRST+5]);
    mixer_bank_light((void*)0x4000,0,BANK_LED_FIRST+5);
    mixer_bank_light((void*)0x4000,1,BANK_LED_FIRST+6);
    mixer_bank_light((void*)0x4000,1,0x41);
    assert(!bank_led[BANK_LED_FIRST+6]&&bank_led[0x41]);
    assert(mixer_control_button(session.control,MIXER_KNOB,1,mixer_control_ticket(session.control)));
    assert(mixer_control_button(session.control,MIXER_KNOB,0,mixer_control_ticket(session.control)));
    mixer_publish_route();assert(!bank_led[BANK_LED_FIRST+6]);
    assert(mixer_control_button(session.control,MIXER_B1,1,mixer_control_ticket(session.control)));
    assert(mixer_control_button(session.control,MIXER_B1,0,mixer_control_ticket(session.control)));
    mixer_publish_route();assert(!bank_led[BANK_LED_FIRST+6]);
    assert(mixer_control_button(session.control,MIXER_B2,1,mixer_control_ticket(session.control)));
    assert(mixer_control_button(session.control,MIXER_B2,0,mixer_control_ticket(session.control)));
    mixer_publish_route();assert(bank_led[BANK_LED_FIRST+6]==1);
    assert(mixer_control_button(session.control,MIXER_B1,1,mixer_control_ticket(session.control)));
    assert(mixer_control_button(session.control,MIXER_B1,0,mixer_control_ticket(session.control)));
    mixer_publish_route();assert(!bank_led[BANK_LED_FIRST+6]);
    pad(4,1);
    pad(4,0);
    drain();
    struct mixer_view_state view;
    mixer_control_view(session.control,0,&view);
    assert(view.page==MIXER_OVERVIEW && view.primary==4 && !stock_pad[0] && !stock_pad[1]);
    for(unsigned i=0;i<BANK_LED_COUNT;++i)assert(bank_led[BANK_LED_FIRST+i]==(i==4));
    /* Capture Shift on pad arrival, not when the FIFO is drained. Track H
     * must also stay in the Mixer instead of invoking native MIDI Config. */
    button(0x31,1);pad(7,1);pad(7,0);button(0x31,0);
    assert(!atomic_load(&native_shift_requested));drain();mixer_control_view(session.control,0,&view);
    assert(mixer_control_active(session.control)&&view.page==MIXER_OVERVIEW&&view.selected==0x90&&view.primary==7);
    pad(7,1);pad(7,0);button(0x31,1);drain();mixer_control_view(session.control,0,&view);
    assert(view.selected==0x80);button(0x31,0);drain();
    pad(4,1);pad(4,0);drain();mixer_control_view(session.control,0,&view);
    assert(view.selected==0x10&&!stock_pad[0]&&!stock_pad[1]);
    puts("PASS production FIFO Shift snapshot: release before dispatch keeps multi-selection, late Shift cannot add, Track H never opens MIDI Config");
    /* All three Routing tabs use the real production input and RGB owner. */
    unsigned original_bank=view.bank;
    button(0x0d,1);button(0x0d,0);button(0x0e,1);button(0x0e,0);drain();
    mixer_control_view(session.control,0,&view);
    assert(view.page==MIXER_INSPECT&&view.route_tab==MIXER_ROUTE_SENDS);
    assert(!mixer_view_sound_pads(&view));
    assert(bank_led[BANK_LED_FIRST+4]==1&&!bank_led[BANK_LED_FIRST+6]);
    uint64_t ignored;assert(!mixer_leds_light(0,0,&ignored));
    assert(atomic_load(&mixer_select_lights[4])==pad_light(view.project->track[4].colour,1.f));
    pad(1,1);pad(1,0);drain();mixer_control_view(session.control,0,&view);
    assert(view.primary==1&&view.bank==original_bank&&bank_led[BANK_LED_FIRST+1]);
    button(0x0e,1);button(0x0e,0);drain();
    pad(15,1);pad(15,0);drain();mixer_control_view(session.control,0,&view);
    assert(view.route_tab==MIXER_ROUTE_KEYS&&view.master);
    for(unsigned i=0;i<BANK_LED_COUNT;++i)assert(!bank_led[BANK_LED_FIRST+i]);
    pad(4,1);pad(4,0);pad(9,1);pad(9,0);drain();mixer_control_view(session.control,0,&view);
    assert(view.primary==4&&!view.master&&view.fx_slot==1); /* Empty position 2 remains selectable. */
    button(0x0d,1);button(0x0d,0);button(0x0d,1);button(0x0d,0);drain();
    mixer_control_view(session.control,0,&view);assert(mixer_view_sound_pads(&view));
    assert(bank_led[BANK_LED_FIRST+6]);
    button(0x0c,1);button(0x0c,0);drain();
    puts("PASS Routing Pads owns sounds/bank, Sends and Sidechain own Track RGB/selection/A-H including Master and FX slots; transitions restore the pad bank");
    uint64_t empty_fx=pad_light(0x808080u,.22f);
    for(unsigned i=8;i<12;++i)assert(atomic_load(&mixer_select_lights[i])==empty_fx);
    for(unsigned i=0;i<3;++i){
        assert(fx_catalog_stage(0,48000,&project.track[4].fx.stage[i]));
        project.track[4].fx.count=i+1;
        assert(mixer_control_confirm(session.control,&project,2+i,1));
        mixer_publish_route();
        for(unsigned slot=0;slot<4;++slot)
            assert(atomic_load(&mixer_select_lights[8+slot])==(slot<=i?pad_light(mixer_fx_slot_rgb(slot),.90f):empty_fx));
    }
    pad(4,1);pad(5,1);pad(5,0);pad(4,0);drain();
    for(unsigned i=0;i<BANK_LED_COUNT;++i)assert(bank_led[BANK_LED_FIRST+i]==(i==4||i==5));
    button(0,1);button(0,0);drain();
    for(unsigned i=0;i<BANK_LED_COUNT;++i)assert(bank_led[BANK_LED_FIRST+i]==(i==4||i==5));
    pad(15,1);pad(15,0);drain();
    for(unsigned i=0;i<BANK_LED_COUNT;++i)assert(!bank_led[BANK_LED_FIRST+i]);
    mixer_bank_light((void*)0x4000,1,BANK_LED_FIRST+2);
    assert(!bank_led[BANK_LED_FIRST+2]);
    mixer_bank_light((void*)0x4000,0,BANK_LED_FIRST+2);
    button(0x0c,1);button(0x0c,0);drain();
    pad(4,1);pad(5,1);pad(5,0);pad(4,0);drain();
    for(unsigned i=8;i<12;++i)assert(atomic_load(&mixer_select_lights[i])==empty_fx);
    pad(4,1);pad(4,0);drain();
    assert(atomic_load(&mixer_select_lights[8])==pad_light(mixer_fx_slot_rgb(0),.90f));
    button(0x23,1);button(0x23,0);drain();
    assert(stock_down[0x23]==0&&stock_up[0x23]==0); /* Mixer overview does not change the native bank. */
    button(1,1);button(1,0);drain();
    button(0x23,1);button(0x23,0);drain();
    mixer_control_view(session.control,0,&view);
    assert(view.page==MIXER_ASSIGN&&view.bank==6&&view.primary==4);
    button(0x36,1);button(0x36,0);drain();
    mixer_control_view(session.control,0,&view);
    assert(view.page==MIXER_ASSIGN&&view.primary==5&&view.bank==6);
    button(0x37,1);button(0x37,0);drain();
    mixer_control_view(session.control,0,&view);
    assert(view.primary==4&&view.bank==6);
    /* Keep the later ownership assertion relative to this verified pair. */
    stock_down[0x36]=stock_up[0x36]=0;
    assert(bank_led[BANK_LED_FIRST+6]==1);
    assert(step_native_browser_bank(-1)==6);
    project.output[97]=2;
    assert(mixer_control_confirm(session.control,&project,5,1));
    mixer_control_presence(session.control,0,UINT64_C(3)<<32,6);
    mixer_publish_route();
    assert(atomic_load(&mixer_select_lights[0])==pad_light(0x102030u,.18f));
    uint64_t other=atomic_load(&mixer_select_lights[1]);
    assert(other==pad_light(0x102031u,.28f)||other==pad_light(MIXER_MUTE_RGB,.90f));
    assert(atomic_load(&mixer_select_lights[2])==0);
    uint64_t colour;
    assert(mixer_leds_light(0,0x123456,&colour)); /* Palette owns unknown/native fallback too. */
    assert(stock_down[0x23]==0&&stock_up[0x23]==0);
    button(0x36,1);drain();
    button(1,1);button(1,0);drain(); /* Return while + is held. */
    button(0x36,0);drain();
    assert(!stock_down[0x36]&&!stock_up[0x36]);
    mixer_control_view(session.control,0,&view);
    assert(view.page==MIXER_OVERVIEW&&view.bank==6&&view.primary==5);
    assert(step_native_browser_bank(-1)==6&&!mixer_leds_light(0,0,&colour));
    pad(4,1);pad(4,0);drain();
    unsigned char knob[16]={0};
    knob[8]=0x10;
    controller(knob);
    drain();
    mixer_control_view(session.control,0,&view);
    assert(view.pending && !stock_cc);
    mixer_control_set_fx_editing(session.control,1);
    button(0,1);button(0,0);drain();
    knob[8]=0x14;knob[9]=115;controller(knob);drain();
    mixer_control_view(session.control,0,&view);
    assert(view.page==MIXER_KNOB_FX&&view.project->track[4].mix.level_db==3&&!stock_cc);
    button(0x2b,1);button(0x2b,0);drain();
    mixer_control_view(session.control,0,&view);
    assert(view.project->track[4].mix.mute&&!stock_down[0x2b]&&!stock_up[0x2b]);
    button(0x31,1);button(0x2b,1);button(0x2b,0);button(0x31,0);drain();
    mixer_control_view(session.control,0,&view);
    assert(!view.project->track[4].mix.mute&&!stock_down[0x2b]&&!stock_up[0x2b]);



    button(7,1);
    button(7,0);
    drain();
    assert(!mixer_control_active(session.control) && stock_down[7]==1 && stock_up[7]==1);
    button(0x2b,1);button(0x2b,0);
    assert(stock_down[0x2b]==1&&stock_up[0x2b]==1);

    button(0x0c,1);
    button(0x0c,0);
    assert(stock_down[0x0c]==1 && stock_up[0x0c]==1);

    /* B1 on the Mixer page leaves to Sample with one stock Sample press. */
    assert(mixer_control_open(session.control,1,0));mixer_publish_route();
    unsigned sample_down=stock_down[6],sample_up=stock_up[6];
    button(0x0c,1);drain();
    assert(!mixer_control_active(session.control)&&stock_down[6]==sample_down+1&&stock_up[6]==sample_up+1);
    assert(bank_led[BANK_LED_FIRST+6]==1);
    button(0x0c,0);drain();assert(stock_down[0x0c]==1&&stock_up[0x0c]==1);

    /* Mode exit remains paired when there is room for only one event. */
    assert(mixer_control_open(session.control,1,0));
    assert(mixer_control_button(session.control,MIXER_PAD_FX,1,mixer_control_ticket(session.control)));
    assert(mixer_control_button(session.control,MIXER_PAD_FX,0,mixer_control_ticket(session.control)));
    mixer_publish_route();
    assert(mixer_leds_light(0,0,&colour));
    struct phone_event dummy={0};
    for(unsigned i=0;i<PHONE_EVENT_CAPACITY-1;++i) assert(phone_events_push(&dummy));
    button(6,1);
    button(6,0);
    assert(stock_down[6]==sample_down+2 && stock_up[6]==sample_up+2);
    drain();
    mixer_tick_ui();
    assert(!mixer_control_active(session.control));
    assert(!mixer_leds_light(0,0,&colour));

    /* Shift+Pad9 is the stock Fader Settings again, on its first down. */
    button(0x31,1);
    pad(8,1);
    drain();
    assert(stock_pad[1]==1 && !mixer_pad_pairs[8]);
    pad(8,0);
    button(0x31,0);
    drain();
    assert(stock_pad[0]==1 && !atomic_load(&native_buttons_down[0x31]));

    /* Arrival-time Shift survives release before FIFO dispatch. Navigation
     * closes the Mixer, passes the native shortcut once and owns its release. */
    {unsigned target=11;
        assert(mixer_control_open(session.control,1,0));mixer_publish_route();
        unsigned before_on=stock_pad[1],before_off=stock_pad[0];
        button(0x31,1);pad(target,1);button(0x31,0);drain();
        assert(!mixer_control_active(session.control)&&stock_pad[1]==before_on+1);
        pad(target,0);drain();assert(stock_pad[0]==before_off+1&&!atomic_load(&native_buttons_down[0x31])&&!mixer_pad_pairs[target]);
    }
    puts("PASS Mixer Shift+Pad12 Song: close Mixer, arrival-time Shift, one native down/up and released-Shift preservation; Shift+Pad8 belongs to Track H");

    fixture_palette_ticket=9;
    pad(14,1);pad(14,1); /* duplicate down must not reserve another up */
    fixture_palette_ticket=0;
    pad(14,0);
    struct phone_event colour_event;
    assert(phone_events_pop(&colour_event)&&colour_event.kind==PHONE_PALETTE_PAD&&
           colour_event.pad==14&&colour_event.down&&colour_event.workflow_ticket==9);
    assert(phone_events_pop(&colour_event)&&colour_event.kind==PHONE_PALETTE_PAD&&
           colour_event.pad==14&&!colour_event.down&&colour_event.workflow_ticket==9);
    assert(!phone_events_pop(&colour_event)&&!palette_pad_pairs[14]);

    fixture_levels=1;fixture_levels_mode=1;
    button(SAMPLE_MODE_BUTTON,1);button(SAMPLE_MODE_BUTTON,1);button(SAMPLE_MODE_BUTTON,0);
    assert(stock_down[LEVELS_MODE_BUTTON]==1&&stock_up[LEVELS_MODE_BUTTON]==1);
    fixture_levels_mode=8;
    button(SAMPLE_MODE_BUTTON,1);button(SAMPLE_MODE_BUTTON,0);
    assert(stock_down[CHOP_MODE_BUTTON]==1&&stock_up[CHOP_MODE_BUTTON]==1);
    modal_open=1;button(SAMPLE_MODE_BUTTON,1);button(SAMPLE_MODE_BUTTON,0);modal_open=0;
    button(SEQ_MODE_BUTTON,1);button(SAMPLE_MODE_BUTTON,1);button(SAMPLE_MODE_BUTTON,0);button(SEQ_MODE_BUTTON,0);
    assert(stock_down[CHOP_MODE_BUTTON]==1&&stock_up[CHOP_MODE_BUTTON]==1);
    fixture_levels=0;

    /* Am MOD uses one Knob FX button, including the Shift Quick drawer.
     * No unavailable/fault/held-Pad-FX path may expose stock Knob FX. */
    fixture_fx_mode=1;mixer_control_close(session.control);mixer_publish_route();
    unsigned native_knob_down=stock_down[0],native_knob_up=stock_up[0];
    button(0,1);button(0,0);drain();assert(mixer_control_active(session.control));
    mixer_control_view(session.control,0,&view);assert(view.page==MIXER_KNOB_FX);
    mixer_control_close(session.control);mixer_publish_route();
    button(0x31,1);button(0,1);button(0,0);button(0x31,0);drain();
    mixer_control_view(session.control,0,&view);assert(view.quick.open&&mixer_quick_surface==0);
    mixer_control_close(session.control);mixer_publish_route();
    atomic_store(&native_buttons_down[1],1);button(0,1);button(0,0);drain();
    atomic_store(&native_buttons_down[1],0);assert(mixer_control_active(session.control));
    mixer_control_close(session.control);mixer_publish_route();
    button(0,1);button(0,0);drain();pad(14,1);pad(14,0);drain();
    mixer_control_view(session.control,0,&view);assert(view.master==2&&view.page==MIXER_KNOB_FX);
    mixer_control_close(session.control);mixer_publish_route();
    /* Compressor deliberately has no Mixer shortcut; neither normal nor
     * Shift+KNOB FX may navigate via Sample. */
    atomic_store(&mixer_route,0);atomic_store(&mixer_last_reasons,2u|128u);
    button(0,1);button(0,0);drain();assert(!mixer_control_active(session.control));
    button(0x31,1);button(0,1);button(0,0);button(0x31,0);drain();assert(!mixer_control_active(session.control)&&!mixer_open_after);
    mixer_publish_route();
    atomic_store(&mixer_route,0);atomic_store(&mixer_last_reasons,~0u);
    button(0,1);button(0,0);button(0x31,1);button(0,1);button(0,0);button(0x31,0);drain();
    mixer_publish_route();atomic_store(&mixer_input_fault,1);button(0,1);button(0,0);drain();atomic_store(&mixer_input_fault,0);
    mixer_publish_route();
    for(unsigned i=0;i<PHONE_EVENT_CAPACITY;++i)assert(phone_events_push(&dummy));
    button(0,1);button(0,0);drain();
    assert(stock_down[0]==native_knob_down&&stock_up[0]==native_knob_up);
    puts("PASS Am MOD Knob FX entry/Shift Quick drawer; held Pad FX, unavailable Mixer, input fault and full FIFO never forward native Knob FX edges");

    /* MIDI Config can own the first B2 while no custom page is active.
     * Numeric ownership must queue BOTH edges instead of hitting stock. */
    atomic_store(&mixer_route,0);fixture_music_owned=0x0d;
    unsigned old_down=stock_down[0x0d],old_up=stock_up[0x0d];
    button(0x0d,1);struct phone_event midi_entry;assert(phone_events_pop(&midi_entry));
    assert(midi_entry.kind==PHONE_BUTTON&&(midi_entry.pad&2u)&&midi_entry.native[8]==0x0d&&midi_entry.native[9]);
    button(0x0d,0);assert(phone_events_pop(&midi_entry));assert(midi_entry.kind==PHONE_BUTTON&&(midi_entry.pad&2u)&&!midi_entry.native[9]);
    assert(stock_down[0x0d]==old_down&&stock_up[0x0d]==old_up);fixture_music_owned=~0u;
    puts("PASS cold MIDI Tools entry through production producer: owned B2 down/up queue while custom UI is inactive");

    /* Step Edit Knob FX must bypass both the Stock FX gesture recognizer
     * and Am MOD Mixer entry, retaining both edges for the editor. */
    fixture_step_active=1;fixture_step_owned=0;
    for(unsigned mode=0;mode<2;++mode){
        fixture_fx_mode=mode;unsigned before_down=stock_down[0],before_up=stock_up[0];
        struct phone_event piano;
        button(0,1);assert(phone_events_pop(&piano));assert(piano.kind==PHONE_BUTTON&&(piano.pad&4u)&&piano.native[9]);
        button(0,0);assert(phone_events_pop(&piano));assert(piano.kind==PHONE_BUTTON&&(piano.pad&4u)&&!piano.native[9]);
        assert(stock_down[0]==before_down&&stock_up[0]==before_up);
    }
    atomic_store(&mixer_input_fault,0); /* preceding FIFO overflow */
    mixer_publish_route();
    button(0x31,1);button(0,1);button(0x31,0);button(0,0);drain();
    mixer_control_view(session.control,0,&view);
    assert(view.quick.open&&mixer_quick_surface==3&&atomic_load(&mixer_quick_route));
    for(unsigned k=0;k<4;++k){
        unsigned char movement[16]={0};movement[8]=k==3?0x64:0x10+k;movement[9]=1;
        fixture_step_cc=movement[8];controller(movement);
        struct phone_event captured;assert(phone_events_pop(&captured));
        assert(captured.kind==PHONE_MIXER_CC&&captured.step_ticket==atomic_load(&mixer_quick_route));
        assert(mixer_dispatch(&captured));
    }
    fixture_step_cc=~0u;
    button(0x0c,1);button(0x0c,0);drain();
    assert(!atomic_load(&mixer_quick_route)&&!mixer_control_active(session.control));
    puts("PASS Step Edit Shift+Knob FX quick drawer, Shift released first, B1 closes");
    fixture_step_active=0;fixture_step_owned=~0u;
    mixer_publish_route();
    puts("PASS Step Edit Piano Roll Knob FX down/up through production producer in both Stock and Am MOD FX modes");
    fixture_knob_fx=1;unsigned char custom_cc[16]={0};custom_cc[8]=0x12;custom_cc[9]=127;
    unsigned before_cc=stock_cc;fixture_step_cc=0x12;controller(custom_cc);
    struct phone_event owned_cc;assert(phone_events_pop(&owned_cc));assert(owned_cc.kind==PHONE_CONTROLLER&&(owned_cc.pad&4u)&&stock_cc==before_cc);
    fixture_step_cc=~0u;fixture_music_cc=0x12;controller(custom_cc);
    assert(phone_events_pop(&owned_cc));assert(owned_cc.kind==PHONE_CONTROLLER&&(owned_cc.pad&2u)&&stock_cc==before_cc);
    fixture_music_cc=~0u;assert(forward_knob_fx(custom_cc)&&stock_cc==before_cc+1);fixture_knob_fx=0;
    fixture_knob_fx=1;unsigned char handoff[16]={0};handoff[9]=1;
    unsigned fx_down=stock_down[0],fx_up=stock_up[0];close_background_knob_fx(handoff,4);
    assert(stock_down[0]==fx_down+1&&stock_up[0]==fx_up+1);
    handoff[8]=0x0d;close_background_knob_fx(handoff,2);assert(stock_down[0]==fx_down+2&&stock_up[0]==fx_up+2);
    handoff[9]=0;close_background_knob_fx(handoff,2);assert(stock_down[0]==fx_down+2);fixture_knob_fx=0;
    puts("PASS Piano Roll and MIDI Tools retain their knobs over a background stock Knob FX page; ordinary FX controls remain native");

    /* Project change revokes the route. */
    mixer_project_changing();
    drain();
    assert(!mixer_native_pads && !mixer_pad_pairs[8]);
    assert(!atomic_load(&mixer_route) && !mixer_control_active(session.control));
    mixer_control_destroy(session.control);session.control=NULL;
    /* A visible hidden Chop root is not a browser or custom workflow.
     * Sequence mute controls must work there, while Mixer/browser retain theirs. */
    fixture_workflow_visible=1;fixture_workflow_blocks=0;step_native_browser_bank(5);atomic_store(&native_mute_mode,1);
    assert(!seqmute_badge_active());fixture_sequence_mutes[1]=1ull<<63;assert(seqmute_badge_active());
    fixture_sequence_index=1;assert(!seqmute_badge_active());fixture_sequence_index=128;assert(!seqmute_badge_active());
    fixture_sequence_index=-1;assert(!seqmute_badge_active());fixture_sequence_index=0;fixture_sequence_mutes[1]=0;
    atomic_store(&native_shift_requested,0);atomic_store(&native_buttons_down[0x31],0);atomic_store(&naming_active,0);
    assert(seqmute_button(0x0e,1)&&fixture_seq_variant);assert(seqmute_button(0x0e,0));
    int seq_selected=-1;
    assert(!strcmp(phone_seqmute_header(1,&seq_selected),"Clear Seq")&&!seq_selected);
    assert(!strcmp(phone_seqmute_header(2,&seq_selected),"Seq: On")&&seq_selected);
    atomic_store(&native_shift_requested,1);assert(!phone_seqmute_header(2,&seq_selected));atomic_store(&native_shift_requested,0);
    assert(seqmute_pad(3,1,0)&&fixture_seq_toggles==1);assert(seqmute_pad(3,0,1));
    fixture_workflow_blocks=1;assert(!seqmute_button(0x0e,1));fixture_workflow_blocks=0;
    atomic_store(&mixer_route,MIXER_OPEN);assert(!seqmute_button(0x0e,1));atomic_store(&mixer_route,0);
    assert(seqmute_button(0x0d,1)&&seqmute_button(0x0d,0));
    atomic_store(&native_mute_mode,0);seqmute_tick();assert(!fixture_seq_variant);
    assert(!phone_seqmute_header(2,&seq_selected));
    fixture_workflow_visible=0;
    puts("PASS Sequence Pad Mutes work over hidden Chop root and respect browser/Mixer ownership and paired releases");
    unsigned up28=stock_up[0x28],down28=stock_down[0x28];
    for(unsigned mixer=0;mixer<2;++mixer){atomic_store(&mixer_route,mixer?MIXER_OPEN:0);atomic_store(&synth_levels_pair,1);
        button(0x28,1);button(0x28,0);drain();assert(!atomic_load(&synth_levels_pair)&&stock_up[0x28]==up28&&stock_down[0x28]==down28);}
    puts("PASS Synth Levels pair: repeat Down and Up stay with original Synth owner after Mixer/source context changes; no native Levels toggle");
#ifdef MPC_PLUGIN_BUTTON_ROUTES_TEST
    mixer_defaults(&project);project.track[0].fx.count=1;project.track[0].fx.stage[0]=(struct fx_stage){.kind=FX_STAGE_EXTERNAL,.native_id=0x58000001,.external_state=42};
    session.control=mixer_control_create(&ops,44100);assert(session.control&&mixer_control_confirm(session.control,&project,1,99)&&mixer_control_open(session.control,1,0));mixer_control_set_fx_editing(session.control,1);
    atomic_store(&mixer_project_invalidated,0);atomic_store(&mixer_input_fault,0);fixture_fx_mode=1;atomic_store(&native_shift_requested,0);atomic_store(&native_buttons_down[0x31],0);mixer_publish_route();
    button(0,1);button(0,0);drain();button(0x6f,1);button(0x6f,0);drain();assert(mixer_control_plugin_editor(session.control));
    unsigned loop_down=stock_down[0x4a],native_on=stock_pad[1],native_off=stock_pad[0];
    button(0x4a,1);pad(1,1);button(0x4a,0);drain();pad(1,0);drain();
    mixer_control_view(session.control,0,&view);assert(!view.plugin_buttons&&view.selected==1&&fixture_plugin_down==1&&fixture_plugin_up==1);
    assert(stock_down[0x4a]==loop_down&&stock_pad[1]==native_on&&stock_pad[0]==native_off);
    button(0x4a,1);drain();mixer_control_view(session.control,0,&view);assert(view.plugin_buttons);
    button(0x31,1);pad(11,1);pad(11,0);button(0x31,0);button(0x4a,0);drain();assert(mixer_control_active(session.control));
    puts("PASS production Loop producer/FIFO: no stock Loop, momentary release after Loop-up, pads retain owner and Shift+Pad12 cannot escape plugin buttons");
    mixer_publish_route();mixer_control_view(session.control,0,&view);unsigned preserved_page=view.parameter_page;
    assert(atomic_load(&mixer_plugin_editing));button(TAP_TEMPO_BUTTON,1);drain();modal_open=1;mixer_tick_ui();
    assert(mixer_control_active(session.control)&&!mixer_capture_route());
    button(TAP_TEMPO_BUTTON,0);drain();mixer_tick_ui();assert(mixer_control_active(session.control));
    modal_open=0;mixer_tick_ui();mixer_control_view(session.control,0,&view);
    assert(mixer_control_active(session.control)&&view.parameter_page==preserved_page&&mixer_capture_route());
    modal_open=1;mixer_tick_ui();assert(!mixer_control_active(session.control));modal_open=0;
    puts("PASS plugin Tap Tempo Down/Up: native modal temporarily owns controls, editor/page survive release; unrelated modal still closes editor");
    mixer_control_destroy(session.control);session.control=NULL;
    session.control=mixer_control_create(&ops,44100);assert(session.control&&mixer_control_confirm(session.control,&project,1,99)&&mixer_control_open(session.control,1,0));
    mixer_control_set_fx_editing(session.control,1);mixer_control_pad(session.control,12,1,mixer_control_ticket(session.control));mixer_control_pad(session.control,12,0,mixer_control_ticket(session.control));mixer_publish_route();
    ui_known=1;ui_thread=pthread_self();
    unsigned native_repeat=stock_down[0x0b];button(0x0b,1);drain();assert(fixture_repeat_held);
    button(0x0d,1);button(0x0d,0);drain();assert(fixture_repeat_rate==240);
    button(0x31,1);button(0x0e,1);button(0x0e,0);button(0x31,0);drain();assert(fixture_repeat_rate==80);
    mixer_control_view(session.control,0,&view);assert(view.synth_page&&!view.synth_keys_setup);
    button(0x0b,0);drain();assert(!fixture_repeat_held&&stock_down[0x0b]==native_repeat);
    fixture_repeat_real=1;
    for(unsigned held=0;held<2;++held){
        button(0x0b,1);drain();
        if(!held){button(0x0b,0);drain();}
        assert(fixture_repeat_host);
        mixer_control_pad(session.control,0,1,mixer_control_ticket(session.control));
        mixer_control_pad(session.control,0,0,mixer_control_ticket(session.control));
        mixer_publish_route();
        assert(!mixer_control_synth_state(session.control,NULL,NULL)&&!fixture_repeat_host&&!fixture_repeat_held);
        if(held){button(0x0b,0);drain();}
        assert(!fixture_repeat_host&&stock_down[0x0b]==native_repeat);
        mixer_control_pad(session.control,12,1,mixer_control_ticket(session.control));
        mixer_control_pad(session.control,12,0,mixer_control_ticket(session.control));
        mixer_publish_route();
    }
    fixture_repeat_real=0;
    puts("PASS Synth Note Repeat through production FIFO: both edges custom, B/Shift choose divisions, no native popup or Synth B action");
    mixer_control_destroy(session.control);session.control=NULL;
#endif
    ui_known=1;ui_thread=pthread_self();atomic_store(&naming_active,0);atomic_store(&mixer_route,MIXER_OPEN);
    for(unsigned sh=0;sh<2;++sh)for(unsigned b=0;b<3;++b){
        static const unsigned expected[2][3]={{480,240,120},{320,160,80}};
        atomic_store(&native_shift_requested,sh);fixture_repeat_held=1;unsigned char event[16]={0};event[8]=0x0c+b;event[9]=1;
        unsigned before=stock_down[0x0c+b];assert(repeat_buttons_ui(event)&&fixture_repeat_rate==expected[sh][b]);
        fixture_repeat_held=0;event[9]=0;assert(repeat_buttons_ui(event)&&stock_down[0x0c+b]==before);
    }
    fixture_repeat_held=0;atomic_store(&native_shift_requested,1);button(0x0b,1);button(0x0d,1);button(0x0b,0);button(0x0d,0);atomic_store(&native_shift_requested,0);drain();assert(fixture_repeat_rate==160);
    atomic_store(&mixer_route,0);fixture_repeat_held=0;
    unsigned char late_repeat[16]={0};late_repeat[8]=0x0c;late_repeat[9]=1;unsigned late_before=stock_down[0x0c];
    assert(repeat_buttons_ui_at(late_repeat,1,0)&&stock_down[0x0c]==late_before);late_repeat[9]=0;assert(repeat_buttons_ui_at(late_repeat,1,0));
    puts("PASS queued NR+B2+NR-Up+B2-Up: captured Shift survives FIFO delay and Repeat release");
    puts("PASS delayed Sample B Down after NR-Up never reaches native background page");
    atomic_store(&sample_performance_keys,1);unsigned nr_native=stock_down[0x0b];
    button(0x0b,1);assert(fixture_repeat_host&&fixture_repeat_held&&stock_down[0x0b]==nr_native);
    struct phone_event owned_nr;assert(phone_events_pop(&owned_nr)&&owned_nr.kind==PHONE_REPEAT_STATE&&owned_nr.down);
    button(0x6c,1);button(0x6c,0);drain();assert(fixture_repeat_rate==240&&stock_down[0x0b]==nr_native);
    button(0x0b,0);assert(!fixture_repeat_host&&!fixture_repeat_held);assert(phone_events_pop(&owned_nr)&&owned_nr.kind==PHONE_REPEAT_STATE&&!owned_nr.down);
    atomic_store(&sample_performance_keys,0);
    puts("PASS actual Sample NR receiver owns Down/Up, never enters native modal/repeater; alias B2 selects 1/16 matching the toolbar");

    puts("PASS production Repeat dispatch helper: B1-B3 override Mixer actions, Shift divisions and B Up after NR release stay paired");
    session.control=mixer_control_create(&ops,44100);
    assert(session.control&&mixer_control_confirm(session.control,&project,1,99)&&mixer_control_open(session.control,1,0));
    mixer_control_pad(session.control,12,1,mixer_control_ticket(session.control));mixer_control_pad(session.control,12,0,mixer_control_ticket(session.control));
    atomic_store(&mixer_project_invalidated,0);atomic_store(&mixer_input_fault,0);atomic_store(&native_shift_requested,0);atomic_store(&native_buttons_down[0x31],0);mixer_publish_route();
    mixer_bank_light((void*)0x4000,1,BANK_LED_FIRST+4);
    for(unsigned letter=0;letter<BANK_LED_COUNT;++letter)assert(!bank_led[BANK_LED_FIRST+letter]);
    puts("PASS physical A-H bank indicators dark on Synth despite native updates");
    arrange_test_layout_owned=1;
    assert(!workflow_synth_chords_available());
    unsigned initial_chord_calls=fixture_chord_calls;
    button(0x4b,1);button(0x4b,0);drain();
    assert(!fixture_chords&&fixture_chord_calls==initial_chord_calls);
    button(0x28,1);button(0x28,0);drain();
    struct mixer_view_state chord_view;mixer_control_view(session.control,0,&chord_view);assert(chord_view.synth_page&&chord_view.synth_keys&&workflow_synth_chords_available());
    uint64_t keyboard_ticket=mixer_control_ticket(session.control);
#ifdef MPC_SAMPLE_LIVE_TUNER
    mixer_publish_route();
    button(0x51,1);button(0x4b,1);button(0x4b,0);button(0x51,0);drain();
    assert(atomic_load(&tuner_win)==2);
    button(0x0d,1);button(0x0d,0);assert(atomic_load(&tuner_key_mode));
    unsigned held_before=fixture_synth_ons,off_before=fixture_synth_offs;
    assert(mixer_control_pad(session.control,1,1,keyboard_ticket)&&fixture_synth_ons==held_before+1);
    button(0x51,1);button(0x4b,1);button(0x4b,0);button(0x51,0);drain();
    assert(atomic_load(&tuner_win)==2);
    assert(mixer_control_pad(session.control,1,0,keyboard_ticket)&&fixture_synth_offs==off_before+1);
    button(0x0c,1);button(0x0c,0);assert(!atomic_load(&tuner_win));
    puts("PASS Synth tuner: Stop+Chop, Key, pad press and release, repeated chord, Back");
#endif
    unsigned keyboard_on=fixture_synth_ons,keyboard_off=fixture_synth_offs;
    assert(mixer_control_pad(session.control,2,1,keyboard_ticket)&&fixture_synth_ons==keyboard_on+1);
    mixer_control_button(session.control,MIXER_SHIFT,1,keyboard_ticket);
    mixer_control_button(session.control,MIXER_KNOB,1,keyboard_ticket);mixer_control_button(session.control,MIXER_KNOB,0,keyboard_ticket);
    mixer_control_button(session.control,MIXER_SHIFT,0,keyboard_ticket);
    mixer_control_view(session.control,0,&chord_view);assert(chord_view.quick.open&&chord_view.synth_keys&&fixture_synth_offs==keyboard_off);
    assert(mixer_control_pad(session.control,2,0,keyboard_ticket)&&fixture_synth_offs==keyboard_off+1);
    assert(mixer_control_pad(session.control,3,1,keyboard_ticket)&&mixer_control_pad(session.control,3,0,keyboard_ticket));
    assert(fixture_synth_ons==keyboard_on+2&&fixture_synth_offs==keyboard_off+2);
    mixer_publish_route();button(0x28,1);button(0x28,0);drain();
    mixer_control_view(session.control,0,&chord_view);assert(chord_view.quick.open&&!chord_view.synth_keys);
    button(0x28,1);button(0x28,0);drain();
    mixer_control_view(session.control,0,&chord_view);assert(chord_view.quick.open&&chord_view.synth_keys);
    mixer_control_button(session.control,MIXER_B1,1,keyboard_ticket);mixer_control_button(session.control,MIXER_B1,0,keyboard_ticket);
    mixer_control_view(session.control,0,&chord_view);assert(!chord_view.quick.open&&chord_view.synth_keys);
    puts("PASS Mixer Synth 16 Levels + Quick: Shift+Knob always opens drawer, held note survives opening, new On/Off remain keyboard-owned, Back retains keys");
    unsigned stop_down=stock_down[0x51],stop_up=stock_up[0x51];
    arrange_test_running=1;
    button(0x51,1);drain();
    assert(!arrange_test_running&&arrange_test_stops==1&&arrange_test_owned);
    button(0x51,0);drain();
    assert(arrange_test_releases==1&&!arrange_test_owned);
    assert(stock_down[0x51]==stop_down&&stock_up[0x51]==stop_up);
    button(0x51,1);button(0x51,0);drain();
    assert(stock_down[0x51]==stop_down+1&&stock_up[0x51]==stop_up+1);
    unsigned record_down=stock_down[0x50],record_up=stock_up[0x50];
    arrange_test_record_route=1;
    button(0x50,1);drain();assert(arrange_test_record_down==1);
    arrange_test_record_route=0;
    button(0x50,0);drain();assert(arrange_test_record_up==1);
    assert(stock_down[0x50]==record_down&&stock_up[0x50]==record_up);
    puts("PASS Mixer physical Stop and Seq Rec deliver paired edges to Arrange");
    unsigned chop_down=stock_down[0x4b],chop_up=stock_up[0x4b],chord_calls=fixture_chord_calls;
    button(0x4b,1);drain();
    assert(!mixer_ui_blocked());mixer_tick_ui();
    button(0x4b,0);drain();mixer_tick_ui();mixer_control_view(session.control,0,&chord_view);
    assert(fixture_chords&&fixture_chord_calls==chord_calls+1&&chord_view.synth_page&&chord_view.synth_keys&&mixer_control_active(session.control));
    button(0x4b,1);button(0x4b,0);drain();mixer_control_view(session.control,0,&chord_view);
    assert(!fixture_chords&&fixture_chord_calls==chord_calls+2&&chord_view.synth_page&&chord_view.synth_keys);
    assert(stock_down[0x4b]==chop_down&&stock_up[0x4b]==chop_up);
    arrange_test_layout_owned=0;
    mixer_control_destroy(session.control);session.control=NULL;
    puts("PASS Mixer 16 Levels then Chop through real producer/FIFO: opens/closes Chords before availability poll, stays in Synth, neither edge reaches stock");
    struct mixer_control*reset_control=mixer_control_create(&ops,44100);
    assert(reset_control&&mixer_control_confirm(reset_control,&project,1,99)&&mixer_control_open(reset_control,1,0));
    uint64_t reset_ticket=mixer_control_ticket(reset_control);
    mixer_control_pad(reset_control,12,1,reset_ticket);mixer_control_pad(reset_control,12,0,reset_ticket);
    mixer_control_button(reset_control,MIXER_LEVELS,1,reset_ticket);mixer_control_button(reset_control,MIXER_LEVELS,0,reset_ticket);
    mixer_control_button(reset_control,MIXER_B2,1,reset_ticket);mixer_control_button(reset_control,MIXER_B2,0,reset_ticket);
    assert(mixer_control_cc(reset_control,0x10,127,reset_ticket));
    struct mixer_view_state reset_view;mixer_control_view(reset_control,0,&reset_view);
    assert(reset_view.synth_keys_setup&&reset_view.synth_transpose!=24);
    atomic_store(&native_buttons_down[0x23],1);
    for(unsigned shift=0;shift<2;++shift)for(unsigned cc=0x10;cc<=0x12;++cc){
        unsigned paints=sample_repaints;assert(mixer_reset_ui(reset_control,cc,(int)shift));
        assert(sample_repaints==paints+1&&atomic_load(&native_buttons_down[0x23]));
        if(!shift&&cc==0x10){mixer_control_view(reset_control,0,&reset_view);assert(reset_view.synth_transpose==24);}
    }
    unsigned paints=sample_repaints;assert(mixer_reset_ui(reset_control,0x14,0)&&sample_repaints==paints+1);
    atomic_store(&native_buttons_down[0x23],0);mixer_control_destroy(reset_control);
    puts("PASS Pad Bank reset repaints the full Mixer/footer before Bank-Up: Synth Transpose16=0 immediately, K1-K3 both Shift layers and fader");
    #include "check_quick_overlay_routes.inc"
    #include "check_performance_routes.inc"
    munmap(image,0x7500000);
    puts("PASS Mixer through production input hooks and shared FIFO: PAD FX+KNOB FX entry, lone FX presses native, track select, Assign bank, K1, Seq exit, B1 exit to Sample, stock Shift+Pad9 and project change");
}
