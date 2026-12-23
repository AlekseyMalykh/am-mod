#include "src/mixer_control.h"
#include "src/fx_catalog.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static struct mixer_project accepted;
static uint64_t revision=1,epoch=10;
static unsigned submissions,busy;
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
    button(c,MIXER_ERASE);assert(view(c).fx_delete);
    cc(c,0x64,127);cc(c,0x14,127);assert(view(c).fx_slot==3&&!view(c).pending);
    button(c,MIXER_B1);assert(!view(c).fx_delete);
    assert(accepted.track[1].fx.count==4);
    button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);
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
    button(c,MIXER_B1);button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);
    assert(accepted.track[1].fx.count==4&&accepted.track[1].fx.stage[0].kind==FX_STAGE_EMPTY);
    /* Restore slot 0, then explicitly free slot 3 for the catalog regression. */
    mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3);mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);
    cc(c,0x64,3);button(c,MIXER_ERASE);button(c,MIXER_B3);ack(c);cc(c,0x64,125);button(c,MIXER_SELECT);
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
static void input_controls(void){
 mixer_defaults(&accepted);accepted.master.mix.level_db=-3;++revision;++epoch;struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);assert(c);
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
 uint64_t t=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,t);button(c,MIXER_KNOB);mixer_control_button(c,MIXER_SHIFT,0,t);
 assert(view(c).master==2&&view(c).page==MIXER_KNOB_FX&&view(c).input_tab==1);
 cc(c,0x14,127);ack(c);assert(accepted.input.mix.level_db>5);mixer_control_reset(c,0x14,0,t);ack(c);assert(accepted.input.mix.level_db==0);
 button(c,MIXER_MUTE);ack(c);assert(accepted.input.mix.mute);button(c,MIXER_MUTE);ack(c);assert(!accepted.input.mix.mute);
 button(c,MIXER_B3);assert(view(c).input_tab==2&&view(c).cursor==0);
 rear_source=0;cc(c,0x10,127);ack(c);assert(accepted.input.mix.pan>.9f);mixer_control_reset(c,0x10,0,t);ack(c);assert(accepted.input.mix.pan==0);rear_source=1;
 while(mixer_view_input_row(view(c).cursor,1)!=0)cc(c,0x64,1);
 unsigned tuner_row=view(c).cursor;
 button(c,MIXER_SELECT);assert(!view(c).input_edit&&view(c).input_tuner); /* Tuner row opens the tuner window */
 cc(c,0x14,127);cc(c,0x64,1);assert(view(c).input_tuner&&view(c).cursor==tuner_row); /* modal */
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
 mixer_control_destroy(c);puts("PASS Input FX entry by Shift+Knob/Pad15, editing and chain bypass isolated from Track/Master; fader/reset safe; navigation exits cleanly");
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
int main(void)
{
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
