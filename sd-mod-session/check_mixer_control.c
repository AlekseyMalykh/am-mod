#include "src/mixer_control.h"
#include "src/fx_catalog.h"
#include "src/arrange_playback_live.h"
#include "src/fx_automation.h"
#include "src/synth_automation.h"
#include "src/pattern_tools.h"
#include "src/synth_values.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static struct mixer_project accepted;
static uint64_t revision=1,epoch=10;
static unsigned submissions,busy;
static unsigned audition_on,audition_off,audition_note;
static int audition_chords;
int chords_active(void){return audition_chords;}
int chords_ui_enable(int on){audition_chords=on;return 1;}
void am_synth_note(unsigned note,unsigned velocity,int on){
    (void)velocity;
    if(on){++audition_on;audition_note=note;}else ++audition_off;
}
static unsigned permanent_slot_fixture;
static uint64_t selected_slot_fixture,preview_fixture;
int pt_synth_slots_initialized(void){return permanent_slot_fixture!=0;}
int pt_synth_slots(uint64_t owners[3],uint64_t*generation,uint64_t*receipt){
    if(!permanent_slot_fixture)return 0;
    owners[0]=73;owners[1]=74;owners[2]=75;*generation=24;*receipt=6;return 1;
}
unsigned workflow_synth_live_slot(void){return permanent_slot_fixture?1:0;}
uint64_t am_synth_track_slot_id(unsigned slot){return permanent_slot_fixture&&slot?72+slot:0;}
int workflow_synth_seq_select(uint64_t id){selected_slot_fixture=id;return 1;}
int workflow_synth_preview_target(uint64_t id,uint64_t generation){preview_fixture=id;(void)generation;return 1;}
static unsigned rear_values[2][6],rear_source=1,rear_busy;
unsigned rear_setting(unsigned ch,unsigned field){return rear_values[ch][field];}
int rear_set_setting(unsigned ch,unsigned field,unsigned value){if(field==4&&rear_busy)return 0;rear_values[ch][field]=value;return 1;}
int rear_native_source(void){return (int)rear_source;}
int rear_native_busy(void){return (int)rear_busy;}
void rear_native_clear(void){}
static int submit(void*u,const struct mixer_project*p,uint64_t expected,uint64_t*next)
{(void)u;if(busy)return 0;assert(expected==revision);accepted=*p;*next=++revision;++submissions;return 1;}
static struct mixer_view_state view(struct mixer_control*c){struct mixer_view_state s;mixer_control_view(c,1000,&s);return s;}
static void button(struct mixer_control*c,enum mixer_action a){uint64_t t=mixer_control_ticket(c);assert(mixer_control_button(c,a,1,t));assert(mixer_control_button(c,a,0,t));}
static void cc(struct mixer_control*c,unsigned k,unsigned v){assert(mixer_control_cc(c,k,v,mixer_control_ticket(c)));}
static void pad(struct mixer_control*c,unsigned p,int down){assert(mixer_control_pad(c,p,down,mixer_control_ticket(c)));}
static void ack(struct mixer_control*c){mixer_control_tick(c);assert(mixer_control_confirm(c,&accepted,revision,epoch));}
static void colour_controls(void)
{
    mixer_defaults(&accepted);++revision;++epoch;struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    /* Defaults: every Track Yellow, Master green. */
    for(unsigned i=0;i<8;++i)assert(accepted.track[i].colour==mixer_colour_at(MIXER_DEFAULT_TRACK_COLOUR));
    assert(accepted.master.colour==0x00c700);
    for(unsigned index=0;index<MIXER_COLOURS;++index){cc(c,0x12,index*128/MIXER_COLOURS+1);ack(c);
        assert(accepted.track[0].colour==mixer_colour_at(index)&&view(c).cursor==PARAM_COLOUR);}
    unsigned unchanged=submissions;cc(c,0x12,(MIXER_COLOURS-1)*128/MIXER_COLOURS+1);mixer_control_tick(c);assert(submissions==unchanged);
    /* Encoder follows the last moved control: colour steps. */
    cc(c,0x64,127);ack(c);assert(accepted.track[0].colour==mixer_colour_at(MIXER_COLOURS-2));
    /* K3 on a group colours every selected Track. */
    pad(c,1,1);pad(c,2,1);pad(c,1,0);pad(c,2,0);cc(c,0x12,0);ack(c);
    assert(accepted.track[1].colour==mixer_colour_at(0)&&accepted.track[2].colour==mixer_colour_at(0)&&accepted.track[0].colour==mixer_colour_at(MIXER_COLOURS-2));
    /* Master colour is fixed. */
    pad(c,15,1);pad(c,15,0);unchanged=submissions;cc(c,0x12,64);mixer_control_tick(c);
    assert(submissions==unchanged&&accepted.master.colour==0x00c700&&!strcmp(mixer_control_message(c),"Master colour is fixed"));
    /* Pad Bank reset: Level 0 dB, Pan centre, Colour Yellow. */
    pad(c,1,1);pad(c,1,0);cc(c,0x14,1);cc(c,0x10,0);ack(c);assert(accepted.track[1].mix.pan==-1&&accepted.track[1].mix.level_db<-50);
    assert(mixer_control_reset(c,0x14,0,mixer_control_ticket(c))&&mixer_control_reset(c,0x10,0,mixer_control_ticket(c))&&mixer_control_reset(c,0x12,0,mixer_control_ticket(c)));ack(c);
    assert(accepted.track[1].mix.level_db==0&&accepted.track[1].mix.pan==0&&accepted.track[1].colour==mixer_colour_at(MIXER_DEFAULT_TRACK_COLOUR));
    mixer_control_destroy(c);
    puts("PASS Yellow/green defaults, absolute K3 colour for the selection, encoder follows last control, fixed Master colour and Pad Bank defaults");
}
static void fx_slots(void)
{
    mixer_defaults(&accepted);++revision;++epoch;struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    mixer_control_set_fx_editing(c,1);
    button(c,MIXER_KNOB);assert(!view(c).fx_catalog);
    cc(c,0x14,115);ack(c);
    assert(accepted.track[0].mix.level_db==3&&view(c).fx_slot==0);
    button(c,MIXER_SELECT);assert(view(c).fx_catalog);
    unsigned categories=fx_mixer_category_count();
    for(unsigned mode=0;mode<3;mode++){
        mixer_control_takeover(c,mode,mode,mode);
        cc(c,0x12,0);
        unsigned previous=0;
        for(unsigned v=1;v<128;v++){
            cc(c,0x12,v);unsigned current=view(c).catalog_filter;
            assert(current>=previous&&current<=previous+1);
            if(current!=previous){cc(c,0x12,v-1);assert(view(c).catalog_filter==current);cc(c,0x12,v);}
            previous=current;
        }
        assert(previous==categories-1);
        for(int v=126;v>=0;--v)cc(c,0x12,(unsigned)v);
        assert(view(c).catalog_filter==0);
    }
    cc(c,0x12,127);assert(view(c).catalog_filter==categories-1);
    assert(mixer_control_reset(c,0x12,0,mixer_control_ticket(c))&&view(c).catalog_filter==0);
    cc(c,0x14,127);ack(c);
    assert(accepted.track[0].mix.level_db==6&&view(c).fx_catalog);
    button(c,MIXER_SELECT);ack(c);
    assert(accepted.track[0].fx.stage[0].eq.count==1);
    button(c,MIXER_B2);ack(c);assert(accepted.track[0].fx.stage[0].bypass==1);
    button(c,MIXER_B2);ack(c);assert(accepted.track[0].fx.stage[0].bypass==0);
    uint64_t ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    button(c,MIXER_B3);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    ack(c);assert(accepted.track[0].fx.stage[0].eq.count==1);
    button(c,MIXER_SELECT);assert(view(c).fx_parameters);
    cc(c,0x14,115);ack(c);
    assert(accepted.track[0].mix.level_db==3&&view(c).fx_parameters&&view(c).fx_slot==0);
    assert(mixer_control_reset(c,0x14,0,ticket));ack(c);
    assert(accepted.track[0].mix.level_db==0&&view(c).fx_parameters);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    for(unsigned i=0;i<4;++i)button(c,MIXER_SELECT);
    ack(c);assert(accepted.track[0].fx.stage[0].eq.count==MIXER_EQ_POINTS);
    assert(accepted.track[0].fx.stage[0].eq.band[3].hz==8000);
    assert(!strcmp(mixer_control_message(c),"Four EQ points maximum"));
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);
    cc(c,0x11,100);
    button(c,MIXER_B2);
    button(c,MIXER_B1);assert(!view(c).fx_parameters);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_ERASE);mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c); /* Shift+Erase copies */
    struct fx_stage copied=accepted.track[0].fx.stage[0];
    assert(copied.eq.count==3&&copied.eq.band[2].gain_db>0&&copied.bypass);
    button(c,MIXER_SELECT);assert(view(c).fx_parameters&&view(c).parameter_page==0);
    cc(c,0x64,127);assert(view(c).parameter_page==2);
    cc(c,0x10,35);mixer_control_tick(c);
    cc(c,0x64,1);assert(view(c).parameter_page==0);
    cc(c,0x11,99);button(c,MIXER_SELECT);assert(view(c).parameter_page==1);
    assert(mixer_control_confirm(c,&accepted,revision,epoch));ack(c);
    assert(view(c).fx_parameters&&view(c).parameter_page==1);
    assert(accepted.track[0].fx.stage[0].eq.band[0].gain_db>0);
    assert(accepted.track[0].fx.stage[0].eq.band[2].hz!=copied.eq.band[2].hz);
    cc(c,0x10,45);cc(c,0x11,10);cc(c,0x12,127);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    cc(c,0x10,0);cc(c,0x11,100);cc(c,0x12,100);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    assert(mixer_control_reset(c,0x10,0,ticket)&&mixer_control_reset(c,0x11,1,ticket));ack(c);
    const struct fx_eq_config*eq=&accepted.track[0].fx.stage[0].eq;
    assert(view(c).parameter_page==1&&eq->band[1].hz==250&&eq->band[1].q==1);
    assert(eq->band[1].gain_db<0&&eq->band[1].type==FX_EQ_NOTCH&&!eq->band[1].enabled&&eq->output_db>0);
    assert(mixer_control_reset(c,0x11,0,ticket)&&mixer_control_reset(c,0x12,0,ticket));
    assert(mixer_control_reset(c,0x10,1,ticket)&&mixer_control_reset(c,0x12,1,ticket));ack(c);
    assert(eq->band[1].gain_db==0&&eq->band[1].type==FX_EQ_BELL&&eq->band[1].enabled&&eq->output_db==0);
    assert(eq->band[0].gain_db>0&&eq->band[2].gain_db==copied.eq.band[2].gain_db);
    button(c,MIXER_ERASE);assert(view(c).fx_delete==MIXER_DELETE_POINT);
    cc(c,0x64,1);assert(view(c).parameter_page==1);
    button(c,MIXER_B1);assert(!view(c).fx_delete&&view(c).fx_parameters&&eq->count==3);
    button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);
    assert(view(c).fx_parameters&&view(c).parameter_page==1&&eq->count==2);
    assert(eq->band[1].gain_db==copied.eq.band[2].gain_db);
    button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);
    assert(view(c).parameter_page==0&&eq->count==1);
    button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);
    assert(view(c).fx_parameters&&eq->count==0&&accepted.track[0].fx.count==1);
    cc(c,0x10,127);mixer_control_tick(c);assert(!view(c).pending);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    button(c,MIXER_SELECT);ack(c);assert(eq->count==1);
    for(unsigned i=0;i<4;++i){button(c,MIXER_BANK_PREVIOUS);ack(c);}
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    assert(eq->count==3);

    if(view(c).fx_parameters)button(c,MIXER_B1);
    pad(c,1,1);pad(c,1,0);assert(!view(c).fx_catalog);
    for(unsigned slot=0;slot<4;++slot){
        if(slot)cc(c,0x64,1);
        assert(view(c).fx_slot==slot);
        mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3); /* Shift+B3 = Paste */
        mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
        assert(accepted.track[1].fx.count==slot+1);
        const struct fx_stage*pasted=&accepted.track[1].fx.stage[slot];
        assert(pasted->eq.count==3&&pasted->eq.band[2].gain_db==copied.eq.band[2].gain_db&&pasted->bypass);
    }
    button(c,MIXER_B3);ack(c);
    assert(accepted.track[1].fx.count==4&&accepted.track[1].mix.solo);
    cc(c,0x64,127);assert(view(c).fx_slot==2);
    button(c,MIXER_SELECT);cc(c,0x11,0);button(c,MIXER_B1);ack(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);cc(c,0x64,1);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
    assert(view(c).fx_slot==3);
    assert(accepted.track[1].fx.stage[3].eq.band[0].gain_db==-18);
    assert(accepted.track[1].fx.stage[2].eq.band[0].gain_db==copied.eq.band[0].gain_db);
    button(c,MIXER_ERASE);ack(c);
    assert(accepted.track[1].fx.count==3&&!view(c).fx_delete);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2); /* Shift+B2 = Chain Bypass */
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    ack(c);assert(accepted.track[1].fx_bypass==1&&!accepted.track[1].mix.mute);
    button(c,MIXER_B1);assert(view(c).page==MIXER_OVERVIEW);
    pad(c,8,1);pad(c,8,0);assert(view(c).fx_parameters&&view(c).fx_slot==0);
    /* Shift+B3 pastes from an effect page and never toggles the chain. */
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    ack(c);assert(accepted.track[1].fx_bypass==1&&!view(c).fx_parameters&&accepted.track[1].fx.count==4);
    button(c,MIXER_SELECT);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    ack(c);assert(accepted.track[1].fx_bypass==0&&view(c).fx_parameters);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    ack(c);assert(accepted.track[1].fx_bypass==1);
    /* Deleting slot 0 leaves a gap; slots 1..3 keep their positions. */
    button(c,MIXER_B1);button(c,MIXER_ERASE);ack(c);
    assert(accepted.track[1].fx.count==4&&accepted.track[1].fx.stage[0].kind==FX_STAGE_EMPTY);
    /* Restore slot 0, then explicitly free slot 3 for the catalog regression. */
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3);mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
    cc(c,0x64,3);button(c,MIXER_ERASE);ack(c);cc(c,0x64,125);button(c,MIXER_SELECT);
    unsigned bank=view(c).bank;
    button(c,MIXER_BANK);assert(view(c).bank==bank);
    button(c,MIXER_BANK_PREVIOUS);assert(view(c).fx_parameters&&view(c).primary==0&&view(c).fx_slot==0);
    button(c,MIXER_BANK_PREVIOUS);assert(view(c).master&&!view(c).fx_parameters);
    button(c,MIXER_BANK_NEXT);assert(!view(c).master&&view(c).primary==0&&view(c).bank==bank);
    button(c,MIXER_BANK_NEXT);assert(view(c).primary==1&&!view(c).fx_parameters);
    button(c,MIXER_KNOB);assert(view(c).page==MIXER_OVERVIEW&&!view(c).fx_parameters);
    pad(c,11,1);pad(c,11,0);assert(view(c).fx_catalog&&view(c).fx_slot==3);
    cc(c,0x64,1);button(c,MIXER_SELECT);ack(c);
    assert(accepted.track[1].fx.count==4);
    button(c,MIXER_SELECT);assert(view(c).fx_parameters);
    const struct fx_stage*delay=&accepted.track[1].fx.stage[3];
    const struct fx_catalog_entry*entry=fx_catalog_find(delay->native_id);
    assert(entry&&entry->count>6);
    cc(c,0x10,0);button(c,MIXER_SELECT);assert(view(c).parameter_page==1);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);cc(c,0x10,127);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
    int mix=fx_catalog_parameter_index(entry,fx_catalog_shift_layer(entry,1)?9:6);
    assert(mix>=0&&delay->parameter[0]==0&&delay->parameter[mix]==1);
    assert(mixer_control_reset(c,0x10,1,ticket));ack(c);
    assert(delay->parameter[mix]==entry->defaults[mix]&&delay->parameter[0]==0);
    assert(view(c).parameter_page==1);

    mixer_control_destroy(c);puts("PASS Mixer FX slots, copy/paste, EQ navigation during edits, parameter resets, deletion and bypass");
}

static struct {unsigned bypass,type,warm,reset;unsigned knob[2][3];int available;} fake;
static int fake_state(struct mixer_sample_comp*k){k->available=fake.available;k->type=fake.type;k->bypass=fake.bypass;k->warm=fake.warm;k->ratio=3;return fake.available;}
static void fake_knob(unsigned sh,unsigned k,unsigned v){fake.knob[sh][k]=v;}
static void fake_reset(unsigned sh,unsigned k){(void)sh;(void)k;++fake.reset;}
static void fake_bypass(void){fake.bypass^=1;}
static void fake_type(void){fake.type^=1;}
static void fake_warm(void){fake.warm^=1;}
static void master_comp_row(void)
{
    static const struct mixer_comp_ops comp={fake_state,fake_knob,fake_reset,fake_bypass,fake_type,fake_warm};
    mixer_defaults(&accepted);++revision;++epoch;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    mixer_control_set_comp_ops(&comp);
    uint64_t ticket=mixer_control_ticket(c);
    mixer_control_set_fx_editing(c,1);
    pad(c,15,1);pad(c,15,0);assert(view(c).master);
    /* Shift+Knob FX: sound 5 sits on Track 3 -> that Track, FX page; no sound -> Master. */
    mixer_control_set_output(c,5,3);
    assert(mixer_control_focus_sound_fx(c,5)&&view(c).page==MIXER_KNOB_FX&&!view(c).master&&view(c).primary==2);
    assert(mixer_control_focus_sound_fx(c,255)&&view(c).page==MIXER_KNOB_FX&&view(c).master);
    button(c,MIXER_KNOB);assert(view(c).page==MIXER_OVERVIEW);pad(c,15,1);pad(c,15,0);
    button(c,MIXER_KNOB);assert(view(c).page==MIXER_KNOB_FX&&view(c).comp.visible);
    /* Four insert positions precede the separately pinned Sample compressor. */
    cc(c,0x64,4);assert(view(c).fx_slot==MIXER_COMP_SLOT);
    cc(c,0x64,1);assert(view(c).fx_slot==MIXER_COMP_SLOT);
    cc(c,0x64,127);assert(view(c).fx_slot==3);cc(c,0x64,1);
    fake.available=0;button(c,MIXER_SELECT);assert(!view(c).fx_parameters);
    fake.available=1;button(c,MIXER_SELECT);assert(view(c).fx_parameters&&view(c).comp.available);
    cc(c,0x10,100);assert(fake.knob[0][0]==100);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);cc(c,0x12,50);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(fake.knob[1][2]==50);
    button(c,MIXER_B2);assert(fake.bypass==1&&view(c).comp.bypass);
    button(c,MIXER_B3);assert(fake.type==1);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_SELECT);assert(fake.warm==1);
    button(c,MIXER_B2);ack(c);assert(accepted.master.fx_bypass==1&&fake.bypass==1); /* Shift+B2 = Chain Bypass */
    button(c,MIXER_B3);ack(c);assert(accepted.master.fx_bypass==1&&!strcmp(mixer_control_message(c),"No effect copied")); /* Shift+B3 = Paste */
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    assert(mixer_control_reset(c,0x11,0,ticket)&&fake.reset==1);
    button(c,MIXER_B1);assert(!view(c).fx_parameters&&view(c).fx_slot==MIXER_COMP_SLOT);
    { /* Shift+DATA on the pinned row toggles the Sample compressor Bypass without opening it */
        unsigned before=fake.bypass;
        mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_SELECT);mixer_control_button(c,MIXER_SHIFT,0,ticket);
        assert(fake.bypass==(before^1u)&&!view(c).fx_parameters);
    }
    /* Not on a Track: the pinned row exists on Master only. */
    button(c,MIXER_B1);pad(c,0,1);pad(c,0,0);assert(!view(c).master&&!view(c).comp.visible);
    mixer_control_destroy(c);mixer_control_set_comp_ops(NULL);
    puts("PASS Master FX: pinned Sample compressor row, knobs, Bypass, Type, Warm, reset and Chain Bypass");
}
static void send_name_history(void)
{
    mixer_defaults(&accepted);++revision;++epoch;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    unsigned bank=view(c).bank;
    button(c,MIXER_BANK);assert(view(c).bank==bank);
    uint64_t ticket=mixer_control_ticket(c);
    cc(c,0x11,127);ack(c);assert(accepted.track[0].mix.send==1);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    cc(c,0x11,16);ack(c);assert(accepted.send_to[0]==2);
    button(c,MIXER_B2);assert(view(c).name_edit&&!view(c).name_pads); /* default: Encoder */
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x64,1);button(c,MIXER_B3);ack(c);assert(!strcmp(accepted.track[0].name,"Urack A"));
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    button(c,MIXER_BANK_PREVIOUS);ack(c);assert(!strcmp(accepted.track[0].name,"Track A"));
    button(c,MIXER_BANK_NEXT);ack(c);assert(!strcmp(accepted.track[0].name,"Urack A"));
    mixer_control_destroy(c);
    /* Mod Setting "Text input: Pads": the track-name editor opens in Pads mode. */
    mixer_defaults(&accepted);++revision;++epoch;
    c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    mixer_control_set_name_pads_default(1);ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);
    assert(view(c).name_edit&&view(c).name_pads);
    button(c,MIXER_ERASE); /* Shift+Erase clears the whole name */
    assert(view(c).name_edit&&!strcmp(view(c).name_edit,"|"));
    mixer_control_set_name_pads_default(0);
    mixer_control_destroy(c);
}
static void group_fader_limits(void)
{
    mixer_defaults(&accepted);
    accepted.track[0].mix.level_db=-60;
    accepted.track[1].mix.level_db=6;
    accepted.track[3].mix.level_db=-INFINITY;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    pad(c,0,1);pad(c,1,1);pad(c,2,1);pad(c,3,1);pad(c,3,0);pad(c,2,0);pad(c,1,0);pad(c,0,0);
    cc(c,0x14,103);cc(c,0x14,127);ack(c);
    assert(accepted.track[0].mix.level_db==-54&&accepted.track[1].mix.level_db==6&&accepted.track[2].mix.level_db==6);
    assert(accepted.track[3].mix.level_db==-54);
    cc(c,0x14,1);ack(c);
    assert(accepted.track[0].mix.level_db==-60&&accepted.track[1].mix.level_db==-54&&accepted.track[2].mix.level_db==-60);
    assert(accepted.track[3].mix.level_db==-INFINITY);
    cc(c,0x14,0);ack(c);
    for(unsigned i=0;i<4;++i)assert(accepted.track[i].mix.level_db==-INFINITY);
    cc(c,0x14,1);ack(c);
    assert(accepted.track[0].mix.level_db==-60&&accepted.track[1].mix.level_db==-54);
    cc(c,0x14,103);ack(c);
    assert(accepted.track[0].mix.level_db==-60&&accepted.track[1].mix.level_db==6&&accepted.track[2].mix.level_db==0);
    cc(c,0x64,2);ack(c);
    assert(accepted.track[0].mix.level_db==-59&&accepted.track[1].mix.level_db==6&&accepted.track[2].mix.level_db==1);
    cc(c,0x64,126);ack(c);
    assert(accepted.track[3].mix.level_db==-INFINITY);
    uint64_t ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    cc(c,0x14,0);ack(c);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x14,0);
    cc(c,0x14,103);ack(c);
    for(unsigned i=0;i<4;++i)assert(accepted.track[i].mix.level_db==0);
    mixer_control_destroy(c);++epoch;
    puts("PASS group fader continues in both directions after individual tracks hit their limits");
}
static void routing_controls(void)
{
    mixer_defaults(&accepted);++revision;++epoch;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    mixer_control_set_fx_editing(c,1);
    pad(c,0,1);pad(c,1,1);pad(c,0,0);pad(c,1,0);
    assert(view(c).selected==3);
    button(c,MIXER_B2);button(c,MIXER_B3);
    assert(view(c).page==MIXER_INSPECT&&view(c).route_tab==MIXER_ROUTE_SENDS);
    cc(c,0x11,18); /* A -> B, before the audio acknowledgement. */
    assert(view(c).project->send_to[0]==2&&view(c).project->send_to[1]==0);
    cc(c,0x12,64);ack(c);
    assert(accepted.send_to[0]==2&&accepted.track[0].mix.send==.5f&&accepted.track[1].mix.send==0);
    unsigned sound_before=view(c).sound,bank_before=view(c).bank;
    pad(c,3,1);pad(c,3,0);assert(view(c).primary==3&&view(c).selected==8);
    assert(view(c).sound==sound_before);
    pad(c,0,1);pad(c,0,0);assert(view(c).primary==0&&view(c).bank==bank_before);

    cc(c,0x10,16);assert(view(c).primary==1&&view(c).selected==2);
    unsigned before=submissions;
    cc(c,0x11,16);ack(c);
    assert(submissions>before&&accepted.send_to[1]==3&&!strstr(mixer_control_message(c),"loop"));
    cc(c,0x11,21);cc(c,0x12,127);ack(c);
    assert(accepted.send_to[1]==3&&accepted.track[1].mix.send==1);
    assert(mixer_control_reset(c,0x11,0,mixer_control_ticket(c)));ack(c);
    assert(!accepted.send_to[1]);
    cc(c,0x10,127);assert(view(c).master);
    before=submissions;cc(c,0x12,50);mixer_control_tick(c);assert(submissions==before);
    button(c,MIXER_B3);assert(view(c).route_tab==MIXER_ROUTE_KEYS);
    pad(c,2,1);pad(c,2,0);assert(view(c).primary==2&&!view(c).master);
    pad(c,15,1);pad(c,15,0);assert(view(c).master);
    uint32_t rgb;assert(!mixer_control_led(c,0,&rgb)&&mixer_control_cursor(c,0)==-1);

    button(c,MIXER_SELECT);ack(c);
    assert(accepted.master.fx.count==1&&accepted.master.fx.stage[0].kind==FX_STAGE_SIDECHAIN);
    cc(c,0x10,32);ack(c);
    assert(fx_sidechain_value(0,accepted.master.fx.stage[0].parameter[0])==2);
    assert(accepted.send_to[1]==0); /* A detector link creates no audio send. */
    cc(c,0x64,64);assert(view(c).fx_slot==0);
    assert(mixer_control_reset(c,0x10,0,mixer_control_ticket(c)));ack(c);
    assert(!fx_sidechain_value(0,accepted.master.fx.stage[0].parameter[0]));
    cc(c,0x10,127);ack(c);
    assert(fx_sidechain_value(0,accepted.master.fx.stage[0].parameter[0])==8);
    button(c,MIXER_SELECT);
    assert(view(c).page==MIXER_KNOB_FX&&view(c).fx_parameters&&view(c).master);
    button(c,MIXER_B1);button(c,MIXER_B1);
    assert(view(c).page==MIXER_OVERVIEW);
    uint64_t ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_BANK_PREVIOUS);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
    assert(!fx_sidechain_value(0,accepted.master.fx.stage[0].parameter[0]));
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_BANK_NEXT);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
    assert(fx_sidechain_value(0,accepted.master.fx.stage[0].parameter[0])==8);
    mixer_control_destroy(c);
    puts("PASS Routing sends isolate active rows, reject loops, restore defaults and create detector-only Sidechain links with FX editor access");
}
static void quick_fx_controls(void){
    mixer_defaults(&accepted);
    ++revision;++epoch;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    uint64_t t=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_KNOB);
    mixer_control_button(c,MIXER_SHIFT,0,t);
    assert(view(c).quick.open);
    button(c,MIXER_B2);assert(view(c).quick.step==4&&view(c).quick.list_count==6);
    unsigned untouched=submissions;cc(c,0x10,127);assert(view(c).quick.slot==0&&submissions==untouched);
    cc(c,0x11,40);assert(view(c).quick.slot==1&&!accepted.quick[1].kind&&submissions==untouched);
    cc(c,0x10,40);button(c,MIXER_B1);assert(!view(c).quick.step&&view(c).quick.open&&!view(c).pending);
    button(c,MIXER_B2);assert(view(c).quick.step==4);
    button(c,MIXER_SELECT);assert(view(c).quick.step==1&&view(c).quick.list_count==4);
    cc(c,0x64,1);button(c,MIXER_B2);
    cc(c,0x64,1);button(c,MIXER_B2);ack(c);
    assert(accepted.quick[0].kind==MIXER_QUICK_PAN&&accepted.quick[0].bus==1);
    cc(c,0x64,3);button(c,MIXER_B2);button(c,MIXER_SELECT);cc(c,0x64,2);button(c,MIXER_B2);
    button(c,MIXER_B2);ack(c);
    assert(accepted.quick[3].kind==MIXER_QUICK_LEVEL&&accepted.quick[3].bus==2);
    cc(c,0x10,64);cc(c,0x10,127);ack(c);assert(view(c).quick.slot==0);
    assert(accepted.track[1].mix.pan>.9f&&accepted.track[2].mix.pan==0);
    mixer_control_button(c,MIXER_SHIFT,1,t);
    cc(c,0x10,0);cc(c,0x10,127);ack(c);
    mixer_control_button(c,MIXER_SHIFT,0,t);
    assert(accepted.track[2].mix.level_db>5.f&&accepted.track[1].mix.level_db==0.f);
    char payload[MIXER_PAYLOAD_BYTES];size_t len=0;struct mixer_project decoded;
    assert(mixer_encode(&accepted,payload,sizeof payload,&len)==MIXER_OK);
    assert(mixer_decode(payload,len,&decoded)==MIXER_OK);
    assert(decoded.quick[0].kind==MIXER_QUICK_PAN&&decoded.quick[0].bus==1);
    assert(decoded.quick[3].kind==MIXER_QUICK_LEVEL&&decoded.quick[3].bus==2);
    button(c,MIXER_B3);ack(c);
    assert(!accepted.quick[3].kind&&accepted.quick[0].kind==MIXER_QUICK_PAN);
    button(c,MIXER_B1);assert(!view(c).quick.open);
    mixer_control_destroy(c);
    puts("PASS Quick FX maps both knob layers independently and persists in the project");
}
#ifdef MPC_MULTI_INPUT_STAGE2
#include "src/synth_channel.h"
static struct am_synth_channel instrument={.id=73,.name="Keys"};
static struct am_synth_channel second_instrument={.id=74,.name="Second"};
static unsigned two_instruments,plugin_choices;
static uint64_t feedback_source,feedback_result;
int am_external_stage_feedback(struct fx_stage*s){if(!feedback_source||s->external_state!=feedback_source)return 0;s->external_state=feedback_result;feedback_source=0;return 1;}
static unsigned copy_fail,copy_calls;
int am_external_stage_capture_clone(struct fx_stage*s){assert(s->external_state==1000);if(copy_fail)return 0;s->external_state=2000;return 1;}
int pt_arr_new_synth_track(const char*name,const struct pt_track_instrument*sound,const struct am_synth_channel*channel,uint64_t generation,uint64_t receipt,uint64_t*out){
    assert(!strcmp(name,"Synth 2")&&sound->synth&&!sound->id&&!sound->follow_input&&generation==24&&receipt==6&&!channel->shared_source);
    if(copy_fail)return 0;
    ++copy_calls;*out=75;return 1;
}
unsigned am_external_instrument_count(void){return two_instruments?2:0;}
uint64_t am_external_instrument_state(unsigned index){assert(two_instruments&&index<2);++plugin_choices;return 1000+index;}
static unsigned synth_update_blocked,synth_updates;
static unsigned char named_parameters[36];
static unsigned create_synth_fail,created_synths;
int pt_arr_add_instrument_track(const char*name,const struct pt_track_instrument*sound,uint64_t*out){
    assert(!strcmp(name,"Synth 3")&&sound->synth&&!sound->follow_input&&!sound->id);
    for(unsigned i=0;i<36;++i)assert(sound->parameters[i]==am_synth_parameter_default(i));
    if(create_synth_fail)return 0;
    ++created_synths;*out=912;return 1;
}
int pt_arr_instrument(uint64_t row,struct pt_track_instrument*out){
    assert(row==912&&created_synths);memset(out,0,sizeof *out);out->synth=1;out->id=74;return 1;
}
uint64_t pt_epoch(void){return 24;}
int pt_arr_synth_by_id(uint64_t id,struct pt_track_instrument*out,char*name,unsigned capacity){
    if(two_instruments&&id==second_instrument.id){memset(out,0,sizeof *out);out->id=id;out->synth=1;out->follow_input=second_instrument.shared_source;return 1;}
    if(id!=instrument.id)return 0;
    memset(out,0,sizeof *out);out->id=id;out->synth=1;out->follow_input=instrument.shared_source;
    memcpy(out->parameters,named_parameters,sizeof named_parameters);
    if(name&&capacity)snprintf(name,capacity,"%s",instrument.name);
    return 1;
}
int mixer_runtime_synth_parameter_set(uint64_t id,unsigned parameter,unsigned value,uint64_t generation,uint64_t serial){
    assert(id==instrument.id&&generation==24&&serial==6&&am_synth_value_valid(parameter,value));
    if(synth_update_blocked)return 0;
    named_parameters[parameter]=(unsigned char)value;return 1;
}
uint64_t pt_serial(void){return 6;}
int pt_arr_synth_channels(struct am_synth_channel*rows,unsigned capacity,uint64_t*generation){
    assert(capacity>=AM_SYNTH_CHANNELS);
    rows[0]=instrument;*generation=24;if(two_instruments){rows[1]=second_instrument;return 2;}return 1;
}
int mixer_runtime_synth_channel_set(const struct am_synth_channel*value,uint64_t generation,uint64_t serial){
    assert(value->id==instrument.id&&generation==24&&serial==6);
    assert(am_synth_channel_valid(value));
    if(synth_update_blocked)return 0;
    ++synth_updates;
    instrument=*value;return 1;
}
int mixer_runtime_synth_peak(uint64_t id,uint64_t generation,float*out){
    assert((id==instrument.id||(two_instruments&&id==second_instrument.id))&&generation==24);*out=.375f;return 1;
}
static void synth_plugin_isolation(void){
    two_instruments=1;plugin_choices=0;
    instrument=(struct am_synth_channel){.id=73,.name="First"};
    mixer_defaults(&accepted);++revision;++epoch;
    accepted.synth_shortcut[0]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=73};
    accepted.synth_shortcut[1]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=74};
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    pad(c,8,1);pad(c,8,0);button(c,MIXER_B2);
    assert(view(c).synth_instrument==73);
    unsigned old_updates=synth_updates;
    button(c,MIXER_B3);assert(view(c).synth_solo&&instrument.solo&&!second_instrument.solo&&view(c).synth_instrument==73);
    button(c,MIXER_B3);assert(!view(c).synth_solo&&!instrument.solo&&!second_instrument.solo);
    assert(synth_updates==old_updates+2);
    puts("PASS instrument B3 solo isolated, reversible and stays in editor");
    uint64_t ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_SELECT);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x64,1);button(c,MIXER_SELECT);ack(c);
    assert(accepted.external_instrument_count==1&&accepted.external_instrument[0].id==73&&accepted.external_instrument[0].state==1000);
    button(c,MIXER_B1);cc(c,0x64,1);button(c,MIXER_B2);assert(view(c).synth_instrument==74);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_SELECT);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x64,2);button(c,MIXER_SELECT);ack(c);
    assert(plugin_choices==2&&accepted.external_instrument_count==2);
    assert(accepted.external_instrument[0].id==73&&accepted.external_instrument[0].state==1000);
    assert(accepted.external_instrument[1].id==74&&accepted.external_instrument[1].state==1001);
    button(c,MIXER_B1);cc(c,0x64,127);permanent_slot_fixture=1;
    button(c,MIXER_LEVELS);assert(view(c).synth_shortcuts&&preview_fixture==73);
    unsigned before_off=audition_off;pad(c,13,1);button(c,MIXER_CHORDS);
    assert(audition_off==before_off+1&&audition_chords);pad(c,13,0);
    cc(c,0x64,1);assert(audition_chords&&view(c).synth_audition&&preview_fixture==74&&selected_slot_fixture==74);
    button(c,MIXER_CHORDS);pad(c,9,1);
    cc(c,0x64,127);pad(c,9,0);
    assert(audition_off==before_off+2&&preview_fixture==73&&selected_slot_fixture==73);
    button(c,MIXER_B3);assert(view(c).synth_audition&&preview_fixture==73);
    button(c,MIXER_B1);assert(view(c).synth_shortcuts&&view(c).synth_audition);
    button(c,MIXER_LEVELS);assert(!preview_fixture);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    pad(c,12,1);pad(c,12,0);pad(c,0,1);pad(c,0,0);
    assert(view(c).synth_shortcut_midi&&view(c).synth_shortcuts);
    button(c,MIXER_B1);assert(!view(c).synth_shortcut_midi);
    button(c,MIXER_B1);assert(!view(c).synth_shortcuts&&view(c).selected);
    button(c,MIXER_KNOB);assert(view(c).page==MIXER_KNOB_FX);
    pad(c,8,1);pad(c,8,0);assert(view(c).synth_shortcuts&&view(c).page==MIXER_OVERVIEW);
    puts("PASS Pad9 channel to FX: keys and chords follow selected ID, release held key once");
    button(c,MIXER_B2);assert(view(c).synth_instrument==73&&selected_slot_fixture==73);
    button(c,MIXER_B1);cc(c,0x64,1);button(c,MIXER_B2);
    assert(view(c).synth_instrument==74&&selected_slot_fixture==74);
    permanent_slot_fixture=0;
    puts("PASS permanent Pad9 target switch: stale live Synth1 cannot replace Synth2 editor/recorder selection");
    button(c,MIXER_B1);cc(c,0x64,127);button(c,MIXER_B2);
    assert(view(c).synth_instrument==73&&view(c).synth_external==1000);
    button(c,MIXER_B1);cc(c,0x64,1);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x64,127);button(c,MIXER_B2);
    assert(view(c).synth_shortcut_assign&&strstr(mixer_control_message(c),"Already used"));
    assert(accepted.synth_shortcut[1].instrument==74&&plugin_choices==2);
    button(c,MIXER_B1);
    /* A legacy project with duplicate IDs must still load, but editing an
     * alias must never replace the first strip's plugin. */
    accepted.synth_shortcut[1].instrument=73;++revision;
    assert(mixer_control_confirm(c,&accepted,revision,epoch));button(c,MIXER_B2);
    assert(view(c).synth_shortcuts&&!view(c).synth_page&&strstr(mixer_control_message(c),"Shared Synth"));
    assert(accepted.external_instrument[0].state==1000&&plugin_choices==2);
    button(c,MIXER_B1);
    /* Real-card regression: Synth1 is Input and Synth2 has a DIFFERENT ID
     * with follow_input=1. Comparing the IDs alone misses the shared owner. */
    second_instrument.shared_source=1;
    accepted.synth_shortcut[0]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INPUT};
    accepted.synth_shortcut[1].instrument=74;++revision;
    assert(mixer_control_confirm(c,&accepted,revision,epoch));button(c,MIXER_B2);
    assert(view(c).synth_shortcuts&&!view(c).synth_page&&strstr(mixer_control_message(c),"Shared Synth"));
    assert(accepted.external_instrument[0].state==1000&&plugin_choices==2);
    button(c,MIXER_B1);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    button(c,MIXER_B2);
    assert(view(c).synth_shortcut_assign&&strstr(mixer_control_message(c),"Already used"));
    /* Copy the real shared Input source, including a distinct external
     * identity. Neither the old row nor its external state is retargeted. */
    button(c,MIXER_B1);
    accepted.external_instrument_count=1;accepted.external_instrument[0].id=0;accepted.external_instrument[0].state=1000;++revision;
    assert(mixer_control_confirm(c,&accepted,revision,epoch));button(c,MIXER_B2);
    assert(view(c).synth_shortcut_assign&&view(c).synth_shortcut_copy);
    copy_fail=1;button(c,MIXER_B3);assert(!copy_calls&&accepted.synth_shortcut[1].instrument==74&&view(c).synth_shortcut_assign);
    copy_fail=0;button(c,MIXER_B3);ack(c);
    assert(copy_calls==1&&accepted.synth_shortcut[1].instrument==75&&!view(c).synth_shortcut_assign);
    assert(accepted.external_instrument_count==2&&accepted.external_instrument[0].id==0&&accepted.external_instrument[0].state==1000);
    assert(accepted.external_instrument[1].id==75&&accepted.external_instrument[1].state==2000);
    second_instrument.shared_source=0;
    mixer_control_destroy(c);two_instruments=0;instrument=(struct am_synth_channel){.id=73,.name="Keys"};
    puts("PASS PAD9 B2 Edit/Shift+DATA: selecting a different plugin for Synth2 preserves Synth1 state and editor target");
}
static void synth_shortcut_controls(void){
    mixer_defaults(&accepted);
    ++revision;++epoch;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    mixer_control_set_fx_editing(c,1);
    for(unsigned track=0;track<8;++track){
        pad(c,track,1);pad(c,track,0);button(c,MIXER_KNOB);
        assert(view(c).page==MIXER_KNOB_FX);
        pad(c,8,1);pad(c,8,0);
        assert(view(c).synth_shortcuts&&!view(c).source_page&&!view(c).fx_parameters&&!view(c).fx_catalog);
        button(c,MIXER_B1);assert(!view(c).synth_shortcuts&&view(c).page==MIXER_OVERVIEW);
    }
    pad(c,8,1);pad(c,8,0);
    assert(view(c).synth_shortcuts&&view(c).synth_strip[0].kind==MIXER_SYNTH_INPUT);
    assert(view(c).synth_strip[1].kind==MIXER_SYNTH_EMPTY);
    assert(view(c).synth_strip[0].midi_channel==5&&view(c).synth_strip[1].midi_channel==6);
    cc(c,0x11,14);assert(view(c).synth_strip[0].output==0);
    cc(c,0x11,15);ack(c);assert(accepted.source_output[0]==1);
    cc(c,0x11,0);ack(c);assert(!accepted.source_output[0]);
    uint64_t midi_ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,midi_ticket);button(c,MIXER_B3);
    mixer_control_button(c,MIXER_SHIFT,0,midi_ticket);
    cc(c,0x64,1);button(c,MIXER_B3);
    assert(view(c).synth_shortcut_midi&&accepted.synth_midi_channel[0]==5);
    cc(c,0x64,6);button(c,MIXER_B3);ack(c);
    assert(!view(c).synth_shortcut_midi&&accepted.synth_midi_channel[0]==12);
    cc(c,0x64,1);
    uint64_t ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x64,2);button(c,MIXER_B2);ack(c);
    assert(accepted.synth_shortcut[1].instrument==73);
    assert(!strcmp(view(c).synth_strip[1].name,"Keys"));
    assert(view(c).synth_strip[1].peak==.375f&&!view(c).synth_strip[1].shared_meter);
    named_parameters[0]=1;named_parameters[1]=80;
    button(c,MIXER_B2);
    assert(view(c).synth_page&&!view(c).synth_shortcuts&&view(c).synth_instrument==73);
    assert(view(c).synth_parameters[0]==1&&view(c).synth_parameters[1]==80);
    cc(c,0x10,127);assert(named_parameters[0]==3);
    synth_update_blocked=1;cc(c,0x10,0);assert(named_parameters[0]==3);
    synth_update_blocked=0;
    assert(mixer_control_reset(c,0x10,0,mixer_control_ticket(c))&&named_parameters[0]==0);
    button(c,MIXER_B1);assert(view(c).synth_shortcuts&&!view(c).synth_instrument&&view(c).synth_shortcut_row==1);
    for(unsigned raw=0;raw<128;++raw){
        cc(c,0x11,raw);assert(instrument.output==(unsigned)raw*9/128);
    }
    mixer_control_takeover(c,0,2,2);
    cc(c,0x11,0);assert(instrument.output==8);
    cc(c,0x11,120);
    for(int raw=119;raw>=0;--raw){
        cc(c,0x11,(unsigned)raw);assert(instrument.output==(unsigned)raw*9/128);
    }
    mixer_control_takeover(c,1,2,2);
    cc(c,0x11,32);assert(instrument.output==0);
    unsigned seen=1;
    for(unsigned raw=33;raw<128;++raw){
        unsigned prev=instrument.output;
        cc(c,0x11,raw);assert(instrument.output>=prev);
        seen|=1u<<instrument.output;
    }
    assert(seen==511&&instrument.output==8);
    mixer_control_takeover(c,2,2,2);
    cc(c,0x10,127);cc(c,0x11,127);
    assert(instrument.pan==50&&instrument.output==8&&accepted.source[0].mix.pan==0);
    instrument.level=-120;
    assert(mixer_control_reset(c,0x10,0,ticket)&&mixer_control_reset(c,0x11,0,ticket)&&mixer_control_reset(c,0x14,0,ticket));
    assert(!instrument.pan&&!instrument.output&&!instrument.level&&accepted.source[0].mix.pan==0&&accepted.source[0].mix.level_db==0);
    cc(c,0x10,127);cc(c,0x11,127);
    char payload[MIXER_PAYLOAD_BYTES];size_t len=0;struct mixer_project decoded;
    assert(mixer_encode(&accepted,payload,sizeof payload,&len)==MIXER_OK);
    assert(mixer_decode(payload,len,&decoded)==MIXER_OK);
    assert(decoded.synth_shortcut[1].kind==MIXER_SYNTH_INSTRUMENT&&decoded.synth_shortcut[1].instrument==73);
    assert(decoded.synth_midi_channel[0]==12&&decoded.synth_midi_channel[1]==6&&decoded.synth_midi_channel[2]==7);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x64,126);button(c,MIXER_B2);ack(c);
    assert(accepted.synth_shortcut[1].kind==MIXER_SYNTH_EMPTY&&instrument.id==73&&instrument.pan==50);
    cc(c,0x64,1);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    create_synth_fail=1;button(c,MIXER_B3);
    assert(view(c).synth_shortcut_assign&&!created_synths&&accepted.synth_shortcut[2].kind==MIXER_SYNTH_EMPTY);
    create_synth_fail=0;button(c,MIXER_B3);ack(c);
    assert(created_synths==1&&!view(c).synth_shortcut_assign&&accepted.synth_shortcut[2].instrument==74&&instrument.id==73);
    button(c,MIXER_B1);
    assert(!view(c).synth_shortcuts);
    mixer_control_destroy(c);
    puts("PASS Pad 9 selects, edits, persists and clears stable Synth shortcuts");
}
static void synth_external_feedback(void){
    mixer_defaults(&accepted);++revision;++epoch;
    instrument=(struct am_synth_channel){.id=73,.name="External FX"};instrument.fx.count=1;
    instrument.fx.stage[0]=(struct fx_stage){.kind=FX_STAGE_EXTERNAL,.native_id=0x58000001,.external_state=3000};
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    feedback_source=3000;feedback_result=3001;synth_update_blocked=1;mixer_control_tick(c);
    assert(!feedback_source&&instrument.fx.stage[0].external_state==3000);
    synth_update_blocked=0;mixer_control_tick(c);assert(instrument.fx.stage[0].external_state==3001);
    feedback_source=3001;feedback_result=3002;synth_update_blocked=1;mixer_control_tick(c);
    instrument.fx.stage[0].external_state=3010;synth_update_blocked=0;mixer_control_tick(c);
    assert(instrument.fx.stage[0].external_state==3010);
    mixer_control_destroy(c);instrument=(struct am_synth_channel){.id=73,.name="Keys"};
    puts("PASS independent Synth FX preset feedback survives busy DSP commit and cannot overwrite a newer explicit edit");
}
static void synth_hs_reset(void){
    mixer_defaults(&accepted);++revision;++epoch;
    instrument=(struct am_synth_channel){.id=73,.name="Keys"};
    unsigned idx=0;while(idx<fx_mixer_catalog_count()&&strcmp(fx_mixer_catalog_at(idx)->name,"HS Heat"))++idx;
    assert(idx<fx_mixer_catalog_count()&&fx_mixer_catalog_stage(idx,44100,&instrument.fx.stage[0]));
    instrument.fx.count=1;
    struct fx_stage defaults=instrument.fx.stage[0];
    accepted.synth_shortcut[1]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=73};
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    pad(c,8,1);pad(c,8,0);cc(c,0x64,1);button(c,MIXER_B3);button(c,MIXER_SELECT);
    assert(view(c).synth_fx_channel&&view(c).fx_parameters);
    for(unsigned page=0;page<3;page++){
        for(int shift=0;shift<2;shift++){
            uint64_t t=mixer_control_ticket(c);
            if(shift)mixer_control_button(c,MIXER_SHIFT,1,t);
            unsigned index=fx_catalog_parameter_index(fx_mixer_catalog_at(idx),page*6+shift*3+1);
            cc(c,0x11,defaults.parameter[index]>.5f?0:127);
            assert(instrument.fx.stage[0].parameter[index]!=defaults.parameter[index]);
            mixer_control_button(c,MIXER_BANK,1,t);
            assert(view(c).parameter_page==page&&mixer_control_reset(c,0x11,shift,t));
            mixer_control_button(c,MIXER_BANK,0,t);
            assert(view(c).parameter_page==page&&instrument.fx.stage[0].parameter[index]==defaults.parameter[index]);
            if(shift)mixer_control_button(c,MIXER_SHIFT,0,t);
        }
        button(c,MIXER_BANK_NEXT);
    }
    assert(view(c).parameter_page==0);
    mixer_control_destroy(c);
    puts("PASS HS Heat Synth FX: PAD BANK resets both layers on all three pages without navigating");
}
static void synth_insert_controls(void){
    mixer_defaults(&accepted);++revision;++epoch;
    instrument=(struct am_synth_channel){.id=73,.name="Keys"};
    accepted.synth_shortcut[1]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=73};
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    assert(mixer_control_source_set(c,1,0,-3.f));mixer_control_tick(c);assert(view(c).pending);
    pad(c,8,1);pad(c,8,0);cc(c,0x64,1);button(c,MIXER_B3);
    assert(view(c).synth_fx_channel&&!view(c).synth_shortcuts&&view(c).page==MIXER_KNOB_FX);
    ack(c);assert(view(c).synth_fx_channel&&!view(c).pending&&accepted.source[1].mix.level_db==-3.f);
    unsigned before=submissions;
    button(c,MIXER_SELECT);assert(view(c).fx_catalog);
    unsigned keys=0,on=audition_on,off=audition_off;
    button(c,MIXER_LEVELS);
    assert(mixer_control_synth_state(c,&keys,NULL)&&keys&&selected_slot_fixture==73);
    pad(c,15,1);assert(audition_on==on+1&&audition_note==75&&view(c).fx_catalog);
    button(c,MIXER_SELECT);pad(c,15,0);assert(audition_off==off+1);
    assert(instrument.fx.count==1&&instrument.fx.stage[0].kind==FX_STAGE_EQ&&instrument.fx.stage[0].eq.count==1);
    button(c,MIXER_SELECT);assert(view(c).fx_parameters);
    button(c,MIXER_CHORDS);assert(audition_chords&&view(c).fx_parameters);
    button(c,MIXER_CHORDS);assert(!audition_chords);
    pad(c,8,1);assert(audition_on==on+2&&audition_note==68);
    cc(c,0x11,127);assert(instrument.fx.stage[0].eq.band[0].gain_db>17);
    button(c,MIXER_LEVELS);pad(c,8,0);assert(audition_off==off+2&&!view(c).synth_audition);
    synth_update_blocked=1;cc(c,0x11,0);
    assert(instrument.fx.stage[0].eq.band[0].gain_db>17&&strstr(mixer_control_message(c),"not applied"));
    synth_update_blocked=0;
    assert(mixer_control_reset(c,0x11,0,mixer_control_ticket(c)));
    assert(instrument.fx.stage[0].eq.band[0].gain_db==0);
    button(c,MIXER_B1);assert(!view(c).fx_parameters&&view(c).synth_fx_channel);
    button(c,MIXER_B2);assert(instrument.fx.stage[0].bypass);
    uint64_t ticket=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    assert(instrument.fx_bypass);
    button(c,MIXER_B3);assert(instrument.solo);button(c,MIXER_MUTE);assert(instrument.mute);
    pad(c,0,1);pad(c,0,0);assert(!view(c).synth_fx_channel&&!view(c).synth_shortcuts&&!accepted.track[0].mix.mute);
    pad(c,8,1);pad(c,8,0);button(c,MIXER_B3);assert(view(c).synth_fx_channel);
    button(c,MIXER_ERASE);
    assert(!instrument.fx.count&&!view(c).fx_delete);
    mixer_control_tick(c);assert(submissions==before&&!accepted.source[0].fx.count&&!accepted.track[0].fx.count);
    button(c,MIXER_B1);assert(view(c).synth_shortcuts&&view(c).page==MIXER_OVERVIEW&&view(c).synth_fx_channel);
    instrument.shared_source=1;
    assert(view(c).synth_strip[1].shared_meter==2);
    button(c,MIXER_B3);assert(view(c).synth_fx_shared&&view(c).source_page==1&&!view(c).synth_fx_channel);
    button(c,MIXER_SELECT);button(c,MIXER_SELECT);ack(c);
    assert(accepted.source[0].fx.count==1&&!instrument.fx.count&&!accepted.track[0].fx.count);
    button(c,MIXER_B1);assert(view(c).synth_shortcuts);
    instrument.shared_source=0;button(c,MIXER_B3);assert(view(c).synth_fx_channel);
    instrument.id=74;
    assert(view(c).synth_shortcuts&&!view(c).synth_fx_channel&&strstr(mixer_control_message(c),"changed"));
    instrument.id=73;
    mixer_control_close(c);assert(mixer_control_open(c,1,0)&&!view(c).synth_fx_channel);
    mixer_control_destroy(c);
    puts("PASS Synth inserts: full EQ add/edit/reset/bypass/delete, Solo/Mute, failed DSP update rollback, isolated project channels, shared Input FX, Back and retired identity");
}
#endif
static void input_controls(void){
 mixer_defaults(&accepted);accepted.master.mix.level_db=-3;++revision;++epoch;struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);assert(c);
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
 uint64_t t=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_KNOB);mixer_control_button(c,MIXER_SHIFT,0,t);
 assert(view(c).quick.open&&view(c).master!=2);
 button(c,MIXER_B1);assert(!view(c).quick.open);
 assert(mixer_control_show_input(c,1));
 assert(view(c).master==2&&view(c).page==MIXER_KNOB_FX&&view(c).input_tab==1);
 cc(c,0x14,127);ack(c);assert(accepted.input.mix.level_db>5);mixer_control_reset(c,0x14,0,t);ack(c);assert(accepted.input.mix.level_db==0);
 button(c,MIXER_MUTE);ack(c);assert(accepted.input.mix.mute);button(c,MIXER_MUTE);ack(c);assert(!accepted.input.mix.mute);
 button(c,MIXER_B3);assert(view(c).input_tab==2&&view(c).cursor==0);
 rear_source=0;cc(c,0x10,127);ack(c);assert(accepted.input.mix.pan>.9f);mixer_control_reset(c,0x10,0,t);ack(c);assert(accepted.input.mix.pan==0);rear_source=1;
 while(mixer_view_input_row(view(c).cursor,1)!=0)cc(c,0x64,1);
 unsigned tuner_row=view(c).cursor;
 button(c,MIXER_SELECT);assert(!view(c).input_edit&&view(c).input_tuner); /* Tuner row opens the tuner window */
 cc(c,0x14,127);cc(c,0x64,1);assert(view(c).input_tuner&&view(c).cursor==tuner_row); /* modal */
 button(c,MIXER_B2);unsigned key_session=view(c).input_tuner;assert(key_session>1);
 button(c,MIXER_SELECT);assert(view(c).input_tuner==key_session);
 button(c,MIXER_B3);assert(view(c).input_tuner>key_session);
 button(c,MIXER_B2);assert(view(c).input_tuner==1);
 button(c,MIXER_B1);assert(!view(c).input_tuner&&view(c).master==2&&view(c).input_tab==2);
 for(unsigned i=0;i<mixer_view_input_rows(1);++i)assert(mixer_view_input_row(i,1)!=8);
 /* Rear mode is edited on its row; K1/K2 remain Input Pan/Threshold. */
 assert(!mixer_input_row_apply(6,0,1,127)&&rear_values[0][4]==4);
 rear_busy=1;assert(mixer_input_row_apply(6,0,1,0)&&rear_values[0][4]==4);rear_busy=0;

 button(c,MIXER_B2);assert(view(c).input_tab==1);button(c,MIXER_SELECT);cc(c,0x10,0);assert(rear_values[0][4]==4);button(c,MIXER_SELECT);ack(c);assert(accepted.input.fx.count==1&&!accepted.master.fx.count&&!accepted.track[0].fx.count);
 button(c,MIXER_SELECT);cc(c,0x10,80);ack(c);assert(rear_values[0][4]==4&&view(c).fx_parameters);button(c,MIXER_B1);
 cc(c,0x14,127);mixer_control_reset(c,0x14,0,t);ack(c);assert(accepted.master.mix.level_db==-3&&accepted.input.mix.level_db==0);
 mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,t);ack(c);assert(accepted.input.fx_bypass&&!accepted.master.fx_bypass);
 mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_B1);mixer_control_button(c,MIXER_SHIFT,0,t);assert(view(c).page==MIXER_OVERVIEW&&view(c).master==1);
 pad(c,14,1);pad(c,14,0);assert(view(c).master==2&&view(c).page==MIXER_KNOB_FX);
 pad(c,0,1);pad(c,0,0);assert(!view(c).master&&!accepted.track[0].fx.count);
 mixer_control_close(c);assert(mixer_control_open(c,1,0));assert(view(c).master!=2);
 mixer_control_destroy(c);puts("PASS Input FX entry from Sources/Pad15, editing and chain bypass isolated from Track/Master; fader/reset safe; navigation exits cleanly");
}
static void takeover_controls(void){
 mixer_defaults(&accepted);++revision;++epoch;
 struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
 mixer_control_takeover(c,0,0,0);
 cc(c,0x10,0);cc(c,0x10,30);ack(c);assert(accepted.track[0].mix.pan==0);
 cc(c,0x10,64);cc(c,0x10,80);ack(c);assert(accepted.track[0].mix.pan>0);
 pad(c,1,1);pad(c,1,0);cc(c,0x10,90);ack(c);assert(accepted.track[1].mix.pan==0);
 cc(c,0x14,0);cc(c,0x14,60);ack(c);assert(accepted.track[1].mix.level_db==0);
 cc(c,0x14,103);cc(c,0x14,110);ack(c);assert(accepted.track[1].mix.level_db>0);
 mixer_control_takeover(c,1,1,1);
 float pan=accepted.track[1].mix.pan;cc(c,0x10,10);ack(c);assert(accepted.track[1].mix.pan==pan);
 cc(c,0x10,11);ack(c);assert(accepted.track[1].mix.pan>pan&&accepted.track[1].mix.pan-pan<.05f);
 cc(c,0x10,127);ack(c);assert(accepted.track[1].mix.pan==1);
 float db=accepted.track[1].mix.level_db;cc(c,0x14,20);ack(c);assert(accepted.track[1].mix.level_db==db);
 cc(c,0x14,127);ack(c);assert(accepted.track[1].mix.level_db==6);
 cc(c,0x14,0);ack(c);assert(isinf(accepted.track[1].mix.level_db));
 mixer_control_close(c);mixer_defaults(&accepted);++revision;++epoch;
 unsigned tube=0;while(fx_catalog_at(tube)->id!=0x61465444)++tube;
 assert(fx_catalog_stage(tube,48000,&accepted.track[0].fx.stage[0]));accepted.track[0].fx.count=1;
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
 pad(c,0,1);pad(c,0,0);mixer_control_set_fx_editing(c,1);button(c,MIXER_KNOB);button(c,MIXER_SELECT);
 mixer_control_takeover(c,0,0,0);
 cc(c,0x10,127);cc(c,0x10,90);ack(c);assert(accepted.track[0].fx.stage[0].parameter[0]==0);
 cc(c,0x10,0);cc(c,0x10,32);ack(c);assert(accepted.track[0].fx.stage[0].parameter[0]>.2f);
 mixer_control_takeover(c,1,1,1);float drive=accepted.track[0].fx.stage[0].parameter[0];
 cc(c,0x10,100);ack(c);assert(accepted.track[0].fx.stage[0].parameter[0]==drive);
 cc(c,0x10,101);ack(c);assert(accepted.track[0].fx.stage[0].parameter[0]>drive);
 cc(c,0x10,127);ack(c);assert(accepted.track[0].fx.stage[0].parameter[0]==1);
 mixer_control_takeover(c,2,2,2);cc(c,0x10,0);ack(c);assert(accepted.track[0].fx.stage[0].parameter[0]==0);
 mixer_control_destroy(c);
 puts("PASS Mixer/FX Pickup and Scaled: no first-event jump, parameter crossing, track rebinding, knob and fader endpoints, Jump restored");
}
static void routing_omits_cycles(void){
 for(unsigned group=0;group<2;++group){
  mixer_defaults(&accepted);accepted.send_to[0]=2;accepted.send_to[1]=3;++revision;++epoch;
  assert((mixer_send_excluded(&accepted,4)&7)==7);
  assert((mixer_send_excluded(&accepted,12)&15)==15);
  struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
  assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));pad(c,2,1);pad(c,2,0);
  if(group){pad(c,2,1);pad(c,3,1);pad(c,2,0);pad(c,3,0);assert(view(c).selected==12);}
  uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);cc(c,0x11,0);ack(c);
  for(unsigned n=0;n<128;++n){cc(c,0x11,n);ack(c);assert(accepted.send_to[2]!=1&&accepted.send_to[2]!=2&&!strstr(mixer_control_message(c),"loop"));}
  for(unsigned n=0;n<12;++n){cc(c,0x64,127);ack(c);assert(accepted.send_to[2]!=1&&accepted.send_to[2]!=2&&!strstr(mixer_control_message(c),"loop"));}
  assert(!accepted.send_to[2]);
  mixer_control_button(c,MIXER_SHIFT,0,ticket);button(c,MIXER_B2);button(c,MIXER_B3);pad(c,2,1);pad(c,2,0);
  cc(c,0x11,0);ack(c); /* Focus To, then sweep the encoder both ways. */
  for(unsigned n=0;n<12;++n){cc(c,0x64,1);ack(c);assert(accepted.send_to[2]!=1&&accepted.send_to[2]!=2&&!strstr(mixer_control_message(c),"loop"));}
  for(unsigned n=0;n<12;++n){cc(c,0x64,127);ack(c);assert(accepted.send_to[2]!=1&&accepted.send_to[2]!=2&&!strstr(mixer_control_message(c),"loop"));}
  assert(!accepted.send_to[2]);mixer_control_destroy(c);
 }
 puts("PASS Send To excludes direct/transitive feedback paths for Route DATA, knobs and grouped sends without loop errors");
}
static void routing_omits_self(void){
 for(unsigned track=0;track<8;++track){
  mixer_defaults(&accepted);++revision;++epoch;
  assert(fx_mixer_catalog_stage(fx_catalog_count(),48000,&accepted.track[track].fx.stage[0]));accepted.track[track].fx.count=1;
  struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
  assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));pad(c,track,1);pad(c,track,0);
  uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);cc(c,0x11,0);ack(c);
  for(unsigned n=0;n<8;++n){cc(c,0x64,1);ack(c);assert(accepted.send_to[track]!=track+1&&!strstr(mixer_control_message(c),"loop"));}
  for(unsigned n=0;n<8;++n){cc(c,0x64,127);ack(c);assert(accepted.send_to[track]!=track+1&&!strstr(mixer_control_message(c),"loop"));}
  assert(!accepted.send_to[track]);
  for(unsigned n=0;n<128;++n){cc(c,0x11,n);ack(c);assert(accepted.send_to[track]!=track+1);}
  mixer_control_button(c,MIXER_SHIFT,0,ticket);
  mixer_control_set_fx_editing(c,1);button(c,MIXER_KNOB);button(c,MIXER_SELECT);
  for(unsigned n=0;n<128;++n){cc(c,0x10,n);ack(c);assert((unsigned)fx_sidechain_value(0,accepted.track[track].fx.stage[0].parameter[0])!=track+1);}
  mixer_control_destroy(c);
 }
 puts("PASS all eight tracks: Send To DATA forward/back and full K2 sweep omit own track; Sidechain Key full K1 sweep omits own track");
}
static void external_fx_erase(void){
    mixer_defaults(&accepted);++revision;++epoch;
    struct fx_chain_config *fx=&accepted.track[0].fx;
    fx->count=2;
    fx->stage[0]=(struct fx_stage){.kind=FX_STAGE_EXTERNAL,.native_id=0x58000001,.external_state=42};
    assert(fx_mixer_catalog_stage(1,44100,&fx->stage[1]));
    struct fx_stage neighbor=fx->stage[1];
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control *c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    mixer_control_set_fx_editing(c,1);
    button(c,MIXER_KNOB);button(c,MIXER_SELECT);
    assert(view(c).fx_parameters);
    button(c,MIXER_ERASE);ack(c);
    assert(!view(c).fx_delete&&!view(c).fx_parameters&&fx->count==2&&fx->stage[0].kind==FX_STAGE_EMPTY);
    assert(!memcmp(&neighbor,&fx->stage[1],sizeof neighbor));
    uint64_t t=mixer_control_ticket(c);
    mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_BANK_PREVIOUS);ack(c);
    assert(fx->stage[0].external_state==42&&fx->stage[0].kind==FX_STAGE_EXTERNAL);
    mixer_control_button(c,MIXER_SHIFT,0,t);
    mixer_control_destroy(c);puts("PASS external FX editor Erase, preserve next slot and Undo");
}
static void plugin_insert_controls(void){
    mixer_defaults(&accepted);++revision;++epoch;
    for(unsigned i=0;i<3;++i)assert(fx_mixer_catalog_stage(i+1,44100,&accepted.track[0].fx.stage[i]));
    accepted.track[0].fx.count=3;struct fx_chain_config before=accepted.track[0].fx;
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
    button(c,MIXER_KNOB);cc(c,0x64,1);assert(view(c).fx_slot==1);
    uint64_t t=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_SELECT);mixer_control_button(c,MIXER_SHIFT,0,t);
    assert(view(c).fx_catalog);button(c,MIXER_SELECT);ack(c);
    assert(accepted.track[0].fx.count==4&&accepted.track[0].fx.stage[1].kind==FX_STAGE_EQ);
    assert(!memcmp(&before.stage[0],&accepted.track[0].fx.stage[0],sizeof(struct fx_stage)));
    assert(!memcmp(&before.stage[1],&accepted.track[0].fx.stage[2],2*sizeof(struct fx_stage)));
    mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_SELECT);
    assert(!view(c).fx_catalog&&!strcmp(mixer_control_message(c),"FX chain full"));
    button(c,MIXER_BANK_PREVIOUS);ack(c);assert(!memcmp(&accepted.track[0].fx,&before,sizeof before));
    button(c,MIXER_BANK_NEXT);ack(c);assert(accepted.track[0].fx.count==4);
    pad(c,7,1);pad(c,7,0);mixer_control_button(c,MIXER_SHIFT,0,t);
    assert(view(c).page==MIXER_OVERVIEW&&view(c).selected==129&&view(c).primary==7);
    for(unsigned filter=0;filter<fx_mixer_category_count();++filter)if(!strcmp(fx_mixer_category_name(filter),"Guitar")||!strcmp(fx_mixer_category_name(filter),"Drive")){
        unsigned found=0;for(unsigned i=0;i<fx_mixer_filtered_count(filter);++i)found+=fx_mixer_catalog_at(fx_mixer_filtered_index(filter,i))->id==0x61464153;
        assert(found==1);
    }
    for(int kind=0;kind<3;++kind)for(unsigned i=0;i<mixer_view_input_rows(kind);++i)assert(mixer_view_input_row(i,kind)!=8);
    mixer_control_destroy(c);puts("PASS insert before selected slot preserves successors, full-chain refusal, Undo/Redo, Shift+Track H from FX, Amp Sim Guitar/Drive and no MIDI Config row");
}
static unsigned automation_armed, automation_events, automation_field, automation_tracks, automation_playing;
static float automation_play_value;
static unsigned automation_publish;
static float automation_value;
int pt_arr_auto_armed(void){return automation_armed;}
int64_t am_arrange_playback_automation_clock(uint64_t *generation,uint64_t *lap)
{*generation=42;*lap=3;return automation_playing?960:-1;}
int pt_arr_auto_mix(uint64_t generation,long double tick,struct am_auto_mix mix[AM_AUTO_TRACKS])
{
    assert(generation==42&&tick==960);
    if(!automation_playing||!automation_publish)return 0;
    memset(mix,0,sizeof(*mix)*AM_AUTO_TRACKS);
    mix[0].mask=(1u<<AM_AUTO_LEVEL)|(1u<<AM_AUTO_PAN);
    mix[0].value[AM_AUTO_LEVEL]=automation_play_value;
    mix[0].value[AM_AUTO_PAN]=.5f;
    return 1;
}
int pt_arr_auto_record(unsigned field,unsigned tracks,const float values[AM_AUTO_TRACKS],
                       uint64_t generation,int64_t tick,uint64_t lap)
{
    assert(generation==42&&tick==960&&lap==3);
    ++automation_events;automation_field=field;automation_tracks=tracks;
    automation_value=values[0];
    return 1;
}
static struct am_auto_plugin_target builtin_target,learned_target;
static unsigned automation_learning;
int pt_arr_auto_learning(void){return automation_learning;}
int pt_arr_auto_learn_target(const struct am_auto_plugin_target*target){
    learned_target=*target;
    automation_learning=0;
    return 1;
}
static float builtin_value;
static unsigned switch_test,switch_count;
static struct am_auto_plugin_target switch_targets[16];
static float switch_values[16];
unsigned pt_arr_auto_target_values(uint64_t generation,unsigned kind,uint64_t instance,long double tick,struct am_auto_plugin_value out[AM_AUTO_PLUGIN_LANES]){
    (void)generation;(void)tick;unsigned n=0;if(!switch_test)return 0;
    for(unsigned i=0;i<switch_count;++i)if(switch_targets[i].kind==kind&&switch_targets[i].instance==instance)
        out[n++]=(struct am_auto_plugin_value){switch_targets[i].parameter,switch_values[i]};
    return n;
}
int pt_arr_auto_plugin_record(const struct am_auto_plugin_target*target,float value,
                             uint64_t generation,int64_t tick,uint64_t lap)
{
    if(switch_test){
        assert(generation==42&&(tick==0||tick==960)&&lap==3);
        unsigned i=0;while(i<switch_count&&(switch_targets[i].kind!=target->kind||switch_targets[i].instance!=target->instance||switch_targets[i].parameter!=target->parameter))++i;
        assert(i<16);if(i==switch_count)++switch_count;switch_targets[i]=*target;switch_values[i]=value;return 1;
    }
    assert(generation==42&&tick==960&&lap==3);
    builtin_target=*target;builtin_value=value;
    return 1;
}
static void switch_control_automation(void){
    mixer_defaults(&accepted);++revision;++epoch;
    accepted.track[0].fx.count=1;accepted.track[0].fx.stage[0].kind=FX_STAGE_EQ;fx_eq_default(&accepted.track[0].fx.stage[0].eq);
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    unsigned before=submissions;switch_test=1;switch_count=0;automation_armed=automation_playing=1;
    button(c,MIXER_MUTE);assert(switch_count==1&&switch_targets[0].kind==AM_AUTO_MIX_SWITCH&&switch_values[0]==1);
    button(c,MIXER_MUTE);assert(switch_values[0]==0); /* Uses automated state; saved base is still zero. */
    button(c,MIXER_B3);assert(switch_count==2&&switch_targets[1].parameter==1&&switch_values[1]==1);
    mixer_control_set_fx_editing(c,1);button(c,MIXER_KNOB);button(c,MIXER_B2);
    assert(switch_count==3&&switch_targets[2].kind==AM_AUTO_FX_SWITCH&&switch_values[2]==1);
    mixer_control_button(c,MIXER_SHIFT,1,mixer_control_ticket(c));button(c,MIXER_B2);
    mixer_control_button(c,MIXER_SHIFT,0,mixer_control_ticket(c));
    assert(switch_count==4&&switch_targets[3].kind==AM_AUTO_MIX_SWITCH&&switch_targets[3].parameter==2&&switch_values[3]==1);
    mixer_control_tick(c);assert(submissions==before);
    struct mixer_project base;int pending=0;assert(mixer_control_source_snapshot(c,&base,&pending));
    assert(!pending&&!base.track[0].mix.mute&&!base.track[0].mix.solo&&!base.track[0].fx_bypass&&!base.track[0].fx.stage[0].bypass);
    automation_armed=automation_playing=switch_test=0;mixer_control_destroy(c);
    puts("PASS switch controls: paired Mute/Solo and stage/chain Bypass record actual toggles, use current automation state and preserve the saved Mixer base");
}
static void quick_fx_automation(void)
{
    mixer_defaults(&accepted);++revision;++epoch;
    struct fx_stage stage={.kind=FX_STAGE_EQ};
    fx_eq_default(&stage.eq);
    stage.eq.count=1;
    stage.eq.band[0]=(struct fx_eq_band){1000,0,.7,FX_EQ_BELL,1};
    accepted.track[1].fx.count=1;accepted.track[1].fx.stage[0]=stage;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    assert(mixer_control_quick_open(c,0));
    button(c,MIXER_B2);button(c,MIXER_SELECT);cc(c,0x64,1);button(c,MIXER_B2);
    cc(c,0x64,2);button(c,MIXER_B2);cc(c,0x64,1);button(c,MIXER_B2);ack(c);
    assert(accepted.quick[0].kind==MIXER_QUICK_EFFECT&&accepted.quick[0].bus==1);
    assert(accepted.quick[0].parameter==FX_AUTO_GAIN);
    unsigned before=submissions;
    automation_armed=automation_playing=1;
    cc(c,0x10,127);mixer_control_tick(c);
    assert(builtin_target.kind==AM_AUTO_BUILTIN_FX&&builtin_target.instance==am_auto_fx_address(2,0,0));
    assert(builtin_target.parameter==FX_AUTO_GAIN&&builtin_value==1);
    assert(submissions==before&&accepted.track[1].fx.stage[0].eq.band[0].gain_db==0);
    automation_armed=automation_playing=0;
    mixer_control_destroy(c);
    puts("PASS Quick FX records the selected cross-channel EQ parameter into Arrange");
}

#ifdef MPC_MULTI_INPUT_STAGE2
static void quick_synth_controls(void){
    mixer_defaults(&accepted);++revision;++epoch;
    instrument=(struct am_synth_channel){.id=73,.name="Keys"};
    for(unsigned i=0;i<36;++i)named_parameters[i]=(unsigned char)am_synth_parameter_default(i);
    instrument.fx.count=1;instrument.fx.stage[0].kind=FX_STAGE_EQ;fx_eq_default(&instrument.fx.stage[0].eq);
    instrument.fx.stage[0].eq.count=1;instrument.fx.stage[0].eq.band[0]=(struct fx_eq_band){1000,0,1,FX_EQ_BELL,1};
    accepted.synth_shortcut[1]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=73};
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);
    assert(c&&mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0)&&mixer_control_quick_open(c,0));
    button(c,MIXER_B2);button(c,MIXER_SELECT);cc(c,0x64,10);button(c,MIXER_B2);cc(c,0x64,2);button(c,MIXER_B2);
    cc(c,0x64,6);button(c,MIXER_B2);ack(c);
    assert(accepted.quick[0].kind==MIXER_QUICK_INSTRUMENT&&accepted.quick[0].instrument==73&&accepted.quick[0].parameter==6);
    cc(c,0x10,64);assert(named_parameters[6]==64);
    cc(c,0x64,1);button(c,MIXER_B2);button(c,MIXER_SELECT);cc(c,0x64,10);button(c,MIXER_B2);cc(c,0x64,3);button(c,MIXER_B2);
    cc(c,0x64,1);button(c,MIXER_B2);ack(c);
    assert(accepted.quick[1].kind==MIXER_QUICK_EFFECT&&accepted.quick[1].instrument==73);
    cc(c,0x11,127);assert(instrument.fx.stage[0].eq.band[0].gain_db==18&&!accepted.source[0].fx.count);
    cc(c,0x64,2);button(c,MIXER_B2);button(c,MIXER_SELECT);cc(c,0x64,10);button(c,MIXER_B2);cc(c,0x64,1);button(c,MIXER_B2);ack(c);
    uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);
    cc(c,0x10,127);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(instrument.pan==50);
    char payload[MIXER_PAYLOAD_BYTES];size_t size=0;struct mixer_project decoded;
    assert(mixer_encode(&accepted,payload,sizeof payload,&size)==MIXER_OK&&mixer_decode(payload,size,&decoded)==MIXER_OK);
    assert(decoded.quick[0].instrument==73&&decoded.quick[1].instrument==73&&decoded.quick[3].instrument==73);
    accepted.synth_shortcut[1]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INPUT};
    ++revision;assert(mixer_control_confirm(c,&accepted,revision,epoch));
    unsigned before=submissions;cc(c,0x10,100);mixer_control_tick(c);
    assert(named_parameters[6]==100&&submissions==before);
    automation_armed=automation_playing=1;cc(c,0x10,127);
    assert(builtin_target.kind==AM_AUTO_SYNTH_INSTANCE&&builtin_target.instance==73&&builtin_target.parameter==6&&builtin_value==1);
    assert(named_parameters[6]==100);
    cc(c,0x11,0);
    assert(builtin_target.kind==AM_AUTO_SYNTH_FX&&builtin_target.instance==73&&builtin_target.parameter==FX_AUTO_GAIN&&builtin_value==0&&instrument.fx.stage[0].eq.band[0].gain_db==18);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);cc(c,0x10,0);mixer_control_button(c,MIXER_SHIFT,0,ticket);
    assert(builtin_target.kind==AM_AUTO_SYNTH_MIX&&builtin_target.instance==73&&builtin_target.parameter==AM_AUTO_PAN&&builtin_value==0&&instrument.pan==50);
    automation_armed=automation_playing=0;
    synth_update_blocked=1;cc(c,0x10,10);assert(named_parameters[6]==100&&strstr(mixer_control_message(c),"not applied"));synth_update_blocked=0;
    instrument.id=74;cc(c,0x10,20);assert(named_parameters[6]==100&&strstr(mixer_control_message(c),"changed"));instrument.id=73;
    mixer_control_destroy(c);
    puts("PASS Quick Synth stable instrument/parameter/FX/Pan bindings, both layers, codec v11, slot reassignment, named automation, failed update and retired identity");
}
#endif
static void builtin_automation_controls(void)
{
    mixer_defaults(&accepted);++revision;++epoch;
    struct fx_stage stage={.kind=FX_STAGE_EQ};
    fx_eq_default(&stage.eq);
    stage.eq.count=1;
    stage.eq.band[0]=(struct fx_eq_band){1000,0,.7,FX_EQ_BELL,1};
    accepted.track[0].fx.count=1;accepted.track[0].fx.stage[0]=stage;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    mixer_control_set_fx_editing(c,1);
    button(c,MIXER_KNOB);
    if(!view(c).fx_parameters)button(c,MIXER_SELECT);
    assert(view(c).fx_parameters);
    unsigned before=submissions;
    automation_armed=automation_playing=1;
    cc(c,0x11,127);mixer_control_tick(c);
    assert(submissions==before&&accepted.track[0].fx.stage[0].eq.band[0].gain_db==0);
    assert(builtin_target.kind==AM_AUTO_BUILTIN_FX&&builtin_target.instance==am_auto_fx_address(1,0,0)&&
           builtin_target.parameter==FX_AUTO_GAIN&&builtin_value==1);
    automation_armed=automation_playing=0;
    automation_learning=1;
    cc(c,0x11,0);mixer_control_tick(c);
    assert(!automation_learning&&learned_target.instance==builtin_target.instance&&learned_target.parameter==FX_AUTO_GAIN);
    assert(submissions==before&&accepted.track[0].fx.stage[0].eq.band[0].gain_db==0);
    cc(c,0x11,127);ack(c);
    assert(submissions==before+1&&accepted.track[0].fx.stage[0].eq.band[0].gain_db==18);
    mixer_control_destroy(c);
    puts("PASS built-in Mixer FX knob records EQ automation and preserves base settings");
}
static void automation_controls(void)
{
    mixer_defaults(&accepted);++revision;++epoch;
    struct mixer_control_ops ops={NULL,submit};
    struct mixer_control *c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
    const unsigned before=submissions;
    automation_armed=automation_playing=1;
    mixer_control_takeover(c,0,2,2);
    cc(c,0x10,0);cc(c,0x10,16);
    assert(!automation_events); /* Pickup did not cross the previous value. */
    cc(c,0x10,127);
    assert(automation_events==1&&automation_field==AM_AUTO_PAN&&automation_tracks==1&&automation_value==1);
    cc(c,0x14,0);
    assert(automation_events==2&&automation_field==AM_AUTO_LEVEL&&automation_tracks==1&&automation_value==-INFINITY);
    mixer_control_tick(c);
    assert(submissions==before&&accepted.track[0].mix.pan==0&&accepted.track[0].mix.level_db==0);
    automation_armed=0;
    automation_publish=1;automation_play_value=-30;
    struct mixer_view_state painted=view(c);
    assert(painted.automation[0].mask==3&&painted.automation[0].value[AM_AUTO_LEVEL]==-30&&painted.automation[0].value[AM_AUTO_PAN]==.5f);
    assert(painted.project->track[0].mix.level_db==0&&painted.project->track[0].mix.pan==0);
    automation_play_value=-12;painted=view(c);assert(painted.automation[0].value[AM_AUTO_LEVEL]==-12);
    automation_playing=automation_publish=0;painted=view(c);assert(!painted.automation[0].mask&&!painted.automation_armed);
    mixer_control_takeover(c,2,2,2);
    cc(c,0x10,127);ack(c);
    assert(submissions==before+1&&accepted.track[0].mix.pan==1&&automation_events==2);
    mixer_control_destroy(c);
    puts("PASS Mixer automation input after takeover leaves base mix and transaction untouched");
}
static unsigned external_reset_calls;
int am_external_automation_target(uint64_t ref,unsigned index,float *value,float *base,struct am_auto_plugin_target *target){
    if((ref!=42&&ref!=43)||index!=2)return 0;
    (void)value;*base=.5f;target->instance=99;target->parameter=index;target->kind=AM_AUTO_EXTERNAL;return 1;
}
int am_external_stage_reset(struct fx_stage*stage,unsigned index){
    if(stage->external_state!=42||index!=2)return 0;
    stage->external_state=43;++external_reset_calls;return 1;
}
static unsigned reset_synth_index,reset_synth_value;
void am_synth_param_set(unsigned index,unsigned value){reset_synth_index=index;reset_synth_value=value;}
static void automation_defaults(void)
{
    mixer_defaults(&accepted);++revision;++epoch;
    accepted.track[0].mix.level_db=-24;accepted.track[1].mix.pan=.6f;
    accepted.track[0].mix.pan=.3f;accepted.track[1].mix.level_db=-9;
    struct fx_stage eq={.kind=FX_STAGE_EQ};fx_eq_default(&eq.eq);eq.eq.count=1;
    eq.eq.band[0]=(struct fx_eq_band){2000,9,.7,FX_EQ_BELL,1};
    accepted.track[2].fx.count=1;accepted.track[2].fx.stage[0]=eq;
    accepted.track[3].fx.count=1;accepted.track[3].fx.stage[0]=(struct fx_stage){.kind=FX_STAGE_EXTERNAL,.native_id=0x58000001,.external_state=42};
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(mixer_control_confirm(c,&accepted,revision,epoch));
    assert(mixer_control_automation_reset(c,0,NULL)&&mixer_control_automation_reset(c,3,NULL));
    struct am_auto_plugin_target target={.instance=am_auto_fx_address(3,0,0),.parameter=FX_AUTO_GAIN,.kind=AM_AUTO_BUILTIN_FX};
    assert(mixer_control_automation_reset(c,AM_AUTO_MIX_LANES,&target));
    target.instance=1;target.kind=AM_AUTO_SYNTH;target.parameter=6;
    assert(mixer_control_automation_reset(c,AM_AUTO_MIX_LANES,&target)&&reset_synth_index==6&&reset_synth_value==100);
    target.instance=99;target.kind=AM_AUTO_EXTERNAL;target.parameter=2;
    assert(mixer_control_automation_reset(c,AM_AUTO_MIX_LANES,&target)&&external_reset_calls==1);
    ack(c);
    assert(accepted.track[3].fx.stage[0].external_state==43);
    assert(accepted.track[0].mix.level_db==0&&accepted.track[1].mix.pan==0);
    assert(accepted.track[0].mix.pan==.3f&&accepted.track[1].mix.level_db==-9);
    assert(accepted.track[2].fx.stage[0].eq.band[0].gain_db==0&&accepted.track[2].fx.stage[0].eq.band[0].hz==2000);
    mixer_control_destroy(c);puts("PASS automation clear resets the actual Mixer, EQ and Synth parameters to Pad Bank defaults");
}
int main(void)
{
#ifdef MPC_MULTI_INPUT_STAGE2
    synth_plugin_isolation();
    synth_shortcut_controls();
    synth_external_feedback();
    synth_insert_controls();
    synth_hs_reset();
#endif
    external_fx_erase();
    quick_fx_controls();
    quick_fx_automation();
    switch_control_automation();
#ifdef MPC_MULTI_INPUT_STAGE2
    quick_synth_controls();
    return 0; /* Other tests target the legacy pre-Stage 2 pad layout. */
#endif
    automation_defaults();
    automation_controls();
    builtin_automation_controls();
    plugin_insert_controls();
    takeover_controls();routing_omits_self();routing_omits_cycles();
    group_fader_limits();
    master_comp_row();
    mixer_defaults(&accepted);accepted.track[0].mix.level_db=-3;accepted.track[1].mix.level_db=-9;accepted.track[2].mix.level_db=-6;
    struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
    assert(!mixer_control_open(c,0,0));assert(mixer_control_confirm(c,&accepted,revision,epoch));assert(!mixer_control_open(c,1,1));assert(mixer_control_open(c,1,0));
    assert(view(c).page==MIXER_OVERVIEW);
    /* PAD FX / KNOB FX pages: B1 or the same button returns to the Mixer. */
    button(c,MIXER_PAD_FX);assert(view(c).page==MIXER_ASSIGN);button(c,MIXER_B1);assert(view(c).page==MIXER_OVERVIEW&&mixer_control_active(c));
    button(c,MIXER_PAD_FX);button(c,MIXER_PAD_FX);assert(view(c).page==MIXER_OVERVIEW);
    button(c,MIXER_KNOB);assert(view(c).page==MIXER_KNOB_FX);button(c,MIXER_B1);assert(view(c).page==MIXER_OVERVIEW);
    /* Held pads group; Shift adds/removes one Track; the last stays. */
    pad(c,0,1);pad(c,1,1);pad(c,2,1);pad(c,1,0);pad(c,0,0);pad(c,2,0);assert(view(c).selected==7&&view(c).primary==0);
    uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);
    pad(c,1,1);pad(c,1,0);assert(view(c).selected==5);pad(c,4,1);pad(c,4,0);assert(view(c).selected==0x15&&view(c).primary==4);
    pad(c,0,1);pad(c,0,0);pad(c,2,1);pad(c,2,0);assert(view(c).selected==0x10);pad(c,4,1);pad(c,4,0);assert(view(c).selected==0x10);
    pad(c,0,1);pad(c,0,0);pad(c,2,1);pad(c,2,0);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(view(c).selected==0x15);
    /* The first position anchors the group without jumping. */
    unsigned fader_submissions=submissions;
    cc(c,0x14,103);mixer_control_tick(c);assert(submissions==fader_submissions&&view(c).cursor==PARAM_LEVEL);
    cc(c,0x14,115);ack(c);
    assert(accepted.track[0].mix.level_db==0&&accepted.track[2].mix.level_db==-3&&accepted.track[4].mix.level_db==3);
    cc(c,0x14,127);ack(c);
    assert(accepted.track[0].mix.level_db==3&&accepted.track[2].mix.level_db==0&&accepted.track[4].mix.level_db==6);
    assert(accepted.track[1].mix.level_db==-9);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    cc(c,0x14,115);ack(c);
    assert(accepted.track[0].mix.level_db==3&&accepted.track[2].mix.level_db==3&&accepted.track[4].mix.level_db==3);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    fader_submissions=submissions;
    cc(c,0x14,116);mixer_control_tick(c);assert(submissions==fader_submissions);
    cc(c,0x14,120);ack(c);
    assert(accepted.track[0].mix.level_db==4&&accepted.track[2].mix.level_db==4&&accepted.track[4].mix.level_db==4);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);
    cc(c,0x14,0);ack(c);assert(isinf(accepted.track[2].mix.level_db));
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    /* Encoder changes the last moved parameter (Level) for the selection. */
    cc(c,0x64,1);ack(c);assert(accepted.track[0].mix.level_db==-60&&accepted.track[2].mix.level_db==-60);
    /* K1: one absolute Pan; encoder follows Pan. */
    cc(c,0x10,0);ack(c);assert(accepted.track[0].mix.pan==-1&&accepted.track[4].mix.pan==-1&&view(c).cursor==PARAM_PAN);
    cc(c,0x64,10);ack(c);assert(fabsf(accepted.track[2].mix.pan+.8f)<1e-5f);
    cc(c,0x11,99);ack(c);assert(accepted.track[0].mix.send==99/127.f&&view(c).cursor==PARAM_SEND);
    unsigned unchanged=submissions;
    button(c,MIXER_SELECT);assert(view(c).cursor==PARAM_COLOUR);
    button(c,MIXER_SELECT);assert(view(c).cursor==PARAM_LEVEL);
    button(c,MIXER_SELECT);assert(view(c).cursor==PARAM_PAN);
    button(c,MIXER_SELECT);assert(view(c).cursor==PARAM_SEND);
    button(c,MIXER_SELECT);button(c,MIXER_SELECT);assert(view(c).cursor==PARAM_LEVEL);
    /* Hardware Mute and B3 Solo for the selection. */
    button(c,MIXER_MUTE);ack(c);assert(accepted.track[0].mix.mute&&accepted.track[2].mix.mute&&accepted.track[4].mix.mute&&!accepted.track[1].mix.mute);
    button(c,MIXER_B3);ack(c);assert(accepted.track[0].mix.solo&&accepted.track[4].mix.solo);
    button(c,MIXER_MUTE);ack(c);assert(!accepted.track[0].mix.mute);
    button(c,MIXER_MUTE);ack(c);assert(accepted.track[4].mix.mute);
    /* Master: one, clears Track selection, no Mute/Solo, Level works. */
    pad(c,15,1);pad(c,15,0);assert(view(c).master&&!view(c).selected);button(c,MIXER_MUTE);assert(!strcmp(mixer_control_message(c),"Master has no Mute/Solo"));
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_MUTE);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
    for(unsigned track=0;track<MIXER_TRACKS;++track)assert(!accepted.track[track].mix.mute);
    assert(accepted.track[0].mix.solo&&accepted.track[4].mix.solo);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3);ack(c);
    assert(view(c).page==MIXER_OVERVIEW&&view(c).master);
    for(unsigned track=0;track<MIXER_TRACKS;++track)assert(!accepted.track[track].mix.solo);
    unchanged=submissions;button(c,MIXER_B3);mixer_control_tick(c);assert(submissions==unchanged);
    button(c,MIXER_BANK_PREVIOUS);ack(c);assert(accepted.track[0].mix.solo&&accepted.track[4].mix.solo);
    button(c,MIXER_BANK_NEXT);ack(c);assert(!accepted.track[0].mix.solo&&!accepted.track[4].mix.solo);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);
    cc(c,0x14,103);ack(c);assert(accepted.master.mix.level_db==0);
    button(c,MIXER_SELECT);assert(view(c).cursor==PARAM_PAN);
    cc(c,0x12,127);assert(view(c).cursor==PARAM_PAN);
    button(c,MIXER_SELECT);assert(view(c).cursor==PARAM_LEVEL);
    pad(c,0,1);pad(c,0,0);assert(!view(c).master&&view(c).selected==1);
    puts("PASS one Mixer page: PAD FX/KNOB FX back on B1, held/Shift multi-select, relative Fader, Shift+Fader, absolute K1 for the selection, encoder follows, Mute button, B3 Solo, Master");
    /* PAD FX: assign sounds to the selected Track; on Master they go to Master. */
    mixer_control_presence(c,1,UINT64_C(1)<<63,7);
    button(c,MIXER_PAD_FX);assert(view(c).page==MIXER_ASSIGN&&view(c).pad_lock);
    unsigned locked_submissions=submissions;
    pad(c,14,1);pad(c,14,0);assert(!strcmp(mixer_control_message(c),"Empty pad"));
    pad(c,15,1);pad(c,15,0);
    assert(!mixer_control_set_output(c,127,1));
    mixer_control_tick(c);assert(submissions==locked_submissions&&accepted.output[127]==0);
    button(c,MIXER_B2);pad(c,15,1);pad(c,15,0);
    assert(view(c).pending&&mixer_control_cursor(c,15)==2);ack(c);
    assert(accepted.output[127]==1);
    button(c,MIXER_B2);pad(c,15,1);pad(c,15,0);
    assert(view(c).project->output[127]==1&&!view(c).pending);
    pad(c,14,1);pad(c,14,0);
    unsigned bank_submissions=submissions;
    button(c,MIXER_BANK);assert(view(c).bank==0&&view(c).sound==14&&view(c).primary==0);
    button(c,MIXER_BANK_PREVIOUS);assert(view(c).bank==0&&view(c).sound==14&&view(c).master);
    button(c,MIXER_BANK_NEXT);assert(view(c).bank==0&&!view(c).master&&view(c).primary==0);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_BANK);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(view(c).bank==7&&view(c).sound==126);
    mixer_control_tick(c);assert(submissions==bank_submissions);
    /* Select pads: the enlarged Track keeps Fader, K1, B2/B3 working. */
    cc(c,0x10,0);ack(c);assert(accepted.track[0].mix.pan==-1&&view(c).page==MIXER_ASSIGN);
    cc(c,0x14,103);ack(c);assert(accepted.track[0].mix.level_db==0);
    button(c,MIXER_MUTE);ack(c);assert(accepted.track[0].mix.mute);button(c,MIXER_MUTE);ack(c);assert(!accepted.track[0].mix.mute);
    button(c,MIXER_B1);pad(c,15,1);pad(c,15,0);button(c,MIXER_PAD_FX);assert(view(c).page==MIXER_ASSIGN);
    assert(mixer_control_cursor(c,15)==1&&view(c).pad_lock);
    pad(c,15,1);pad(c,15,0);assert(view(c).project->output[127]==1&&!view(c).pending);
    button(c,MIXER_B2);assert(!view(c).pad_lock);
    button(c,MIXER_BANK_NEXT);button(c,MIXER_BANK_NEXT);
    assert(view(c).primary==1&&!view(c).master&&!view(c).pad_lock);
    pad(c,15,1);pad(c,15,0);ack(c);assert(accepted.output[127]==2);
    button(c,MIXER_BANK_PREVIOUS);button(c,MIXER_BANK_PREVIOUS);
    assert(view(c).master&&!view(c).pad_lock);
    pad(c,15,1);pad(c,15,0);ack(c);assert(accepted.output[127]==0&&mixer_control_cursor(c,15)==2);
    button(c,MIXER_B1);button(c,MIXER_PAD_FX);assert(view(c).pad_lock);
    button(c,MIXER_B1);pad(c,0,1);pad(c,0,0);
    unchanged=submissions;button(c,MIXER_B2);
    assert(view(c).page==MIXER_INSPECT);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_BANK_PREVIOUS);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);mixer_control_tick(c);
    assert(submissions==unchanged&&view(c).bank==7);
    button(c,MIXER_BANK);assert(view(c).primary==1&&view(c).bank==7);
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_BANK);
    mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(view(c).primary==0&&view(c).bank==7);
    button(c,MIXER_BANK_NEXT);assert(view(c).bank==0&&view(c).primary==0);
    cc(c,0x10,127);cc(c,0x14,127);pad(c,15,1);pad(c,15,0);mixer_control_tick(c);assert(submissions==unchanged);
    button(c,MIXER_PAD_FX);assert(view(c).page==MIXER_OVERVIEW);
    pad(c,0,1);pad(c,1,1);pad(c,0,0);pad(c,1,0);button(c,MIXER_PAD_FX);assert(view(c).page==MIXER_OVERVIEW&&!strcmp(mixer_control_message(c),"Select one Track"));
    pad(c,0,1);pad(c,0,0);
    puts("PASS all-bank occupied-only routing, white cursor on the selected Track, Master assign, read-only Inspect");
    busy=1;cc(c,0x10,127);mixer_control_tick(c);assert(view(c).pending);busy=0;ack(c);
    cc(c,0x10,64);mixer_control_tick(c);cc(c,0x10,12);assert(mixer_control_confirm(c,&accepted,revision,epoch));ack(c);
    assert(mixer_project_valid(&accepted));
    /* B1 on the Mixer page closes it and asks the owner for native Sample. */
    ticket=mixer_control_ticket(c);assert(!mixer_control_exit_requested(c));
    assert(mixer_control_button(c,MIXER_B1,1,ticket)&&!mixer_control_active(c));
    assert(mixer_control_exit_requested(c)&&!mixer_control_exit_requested(c));assert(mixer_control_button(c,MIXER_B1,0,ticket));
    assert(mixer_control_open(c,1,0));ticket=mixer_control_ticket(c);
    assert(mixer_control_button(c,MIXER_B2,1,ticket));pad(c,3,1);
    assert(!mixer_control_button(c,MIXER_NATIVE_MODE,1,ticket)&&!mixer_control_active(c));assert(mixer_control_ticket(c)!=ticket);
    assert(mixer_control_button(c,MIXER_B2,0,ticket));assert(mixer_control_pad(c,3,0,ticket));assert(!mixer_control_button(c,MIXER_B2,1,mixer_control_ticket(c)));assert(!mixer_control_cc(c,0x10,1,ticket));
    assert(mixer_control_open(c,1,0));ticket=mixer_control_ticket(c);++epoch;++revision;assert(mixer_control_confirm(c,&accepted,revision,epoch)&&!mixer_control_active(c));assert(mixer_control_ticket(c)!=ticket);
    mixer_control_destroy(c);puts("PASS coalesced confirmed edits, busy retry, B1 exit to Sample, mode exit, stale tickets/paired release recovery and Load/New epoch invalidation");colour_controls();fx_slots();send_name_history();routing_controls();input_controls();return 0;
}
