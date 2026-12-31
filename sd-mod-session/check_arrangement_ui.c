#define AM_ARRANGE_AUDIO_DIRECTORY "/tmp"
/* Real SongScreen hook + production Arrange overlay, native graphics/model
 * fixtures. Runs the entire existing Sequential/Export regression first. */
#define MPC_PATTERN_TOOLS_TRIAL 1
#define SONG_UI_PROOF_MAIN sequential_main
#include "check_song_ui.c"
#undef SONG_UI_PROOF_MAIN
static char pattern_library_root[1024];
int am_midi_file_root(char*out,size_t size){return pattern_library_root[0]&&snprintf(out,size,"%s",pattern_library_root)>0&&strlen(pattern_library_root)<size;}
static unsigned automation_reset_calls,automation_reset_lane,automation_reset_refuse;
static struct am_auto_plugin_target automation_reset_target;
int am_automation_reset_parameter(unsigned lane,const struct am_auto_plugin_target*target){
    ++automation_reset_calls;automation_reset_lane=lane;
    if(target)automation_reset_target=*target;
    return !automation_reset_refuse;
}
static unsigned mixer_requests,mixer_arrange_fixture;
static unsigned quick_paints;
void phone_native_quick_paint(void*g){assert(g==(void*)0x10);++quick_paints;}
int phone_native_arrange_mixer(void){return mixer_arrange_fixture;}
void phone_native_open_mixer(void){++mixer_requests;}
static int empty_sequence_fixture;
static int colour_sequence_fixture;
int step_native_read_seq(void*sequencer,int slot,struct step_event*out,unsigned cap,unsigned*count,int64_t*length,const char**key,int map[128]){
 (void)sequencer;(void)out;(void)cap;
 if(colour_sequence_fixture){assert(cap);memset(out,0,sizeof *out);out->type=3;out->data[32]=36;out->data[34]=100;float velocity=.7f;memcpy(out->data,&velocity,4);*count=1;*length=3840;*key="program";for(unsigned i=0;i<128;++i)map[i]=(int)i;return slot;}
 if(!empty_sequence_fixture)return -1;
 *count=0;*length=7680;*key="program";for(unsigned i=0;i<128;++i)map[i]=(int)i;return slot;
}
static unsigned own_test,own_status,own_calls,own_stops;
static int64_t own_left,own_right,own_at,own_tick;
static unsigned preview_calls,preview_loop;static struct pt_audio_edit preview_edit;
int am_arrange_playback_audio_preview(uint64_t id,const struct pt_audio_edit*edit,int64_t offset,int64_t length,unsigned loop,double bpm){
 struct pt_arr_clip clip;assert(pt_arr_clip_by_id(id,&clip)&&clip.audio&&offset>=0&&length>0&&bpm>=20);++preview_calls;preview_edit=*edit;preview_loop=loop;own_tick=clip.start;own_status=1;return 1;
}
int step_native_arrange_synth_prepare(void){return 1;}
int am_arrange_playback_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm){
 (void)loop;assert(bpm>=20);if(!own_test)return 0;
 ++own_calls;own_left=from;own_right=to;own_at=at;own_tick=at;own_status=own_test==2?4:1;return 1;
}
void am_arrange_playback_stop(void){++own_stops;own_status=own_status==4?0:3;}
unsigned am_arrange_playback_state(void){return own_status;}
int64_t am_arrange_playback_clock(uint64_t*serial,unsigned*running){if(serial)*serial=7;if(running)*running=own_status==2;return own_tick;}
void am_arrange_playback_collect(void){}
int step_native_browser_bank(int bank){static int selected=0;if(bank>=0)selected=bank;return selected;}
static unsigned transport_state=2,native_stop_requests;
void phone_native_transport_stop(void){++native_stop_requests;}
static unsigned export_render_calls,export_audio_mode;
static int export_render_result=-1,private_export_state;
static unsigned private_export_submits;
int step_native_prepare_arrangement_export(char*message,unsigned size){++export_render_calls;snprintf(message,size,"Export preparation fixture");if(export_render_result>0)export_audio_mode=2;return export_render_result;}
int resample_stock_arrange_status(unsigned*p){if(p)*p=50;return private_export_state;}
void resample_stock_arrange_cancel(void){private_export_state=-1;}
void resample_stock_arrange_forget(void){private_export_state=0;}
const char*resample_stock_arrange_error(void){return "Fixture export cancelled";}
int rear_arrange_export_submit(const char*path){assert(!strcmp(path,"/tmp/Arrange-check-not-written.wav"));++private_export_submits;private_export_state=2;return 1;}
int rear_arrange_export_poll(void){return private_export_state==2?1:2;}
int startup_song_export_reserve(int external,const char*name,char*out,size_t size){assert(external&&name&&*name);return snprintf(out,size,"/tmp/Arrange-check-not-written.wav")<(int)size;}

void step_native_set_audio_direct(int on){export_audio_mode=(unsigned)on;}
int step_native_render_arrangement_slot(void*seq,int slot,int confirm,char*message,unsigned size){
 (void)seq;(void)slot;(void)confirm;(void)message;(void)size;assert(!"Arrange must never call a service-slot renderer");return -1;
}
unsigned step_native_transport_state(void){return transport_state;}
static int transport_sequence=127;
void step_native_transport_view(struct step_transport_view*out){*out=(struct step_transport_view){transport_state,1,transport_sequence,0,0,960};}
static int64_t transport_ticks;
int64_t step_native_arrange_clock_ticks(uint64_t*serial,unsigned*running){if(serial)*serial=1;if(running)*running=(transport_state&3u)==3u;return transport_ticks;}
/* Song handoff fixture. The real reused editor is tested with poisoned
 * Events pointers in check_pattern_ui_native.c, not duplicated here. */
static void __attribute__((unused)) transition_insert(void**ctx,void*song,long step,int seq,int rep){
    FIELD(controller_obj,0x292,unsigned char)=1;FIELD(controller_obj,0x294,int)=(int)step;op_insert(ctx,song,step,seq,rep);
}
static unsigned returned_to_song;
int phone_native_show_song(void){++returned_to_song;return 1;}
static int bridge_active;static uint64_t bridge_id;static int64_t bridge_phase;
static unsigned bridge_controls,bridge_down,bridge_up,bridge_paints,bridge_pads;
static void(*bridge_redraw)(void);
static uint64_t bridge_clip;static void(*bridge_separated)(uint64_t);
int step_pattern_open(uint64_t id,int64_t phase,void(*redraw)(void)){bridge_active=1;bridge_id=id;bridge_phase=phase;bridge_redraw=redraw;return 1;}
int step_pattern_open_clip(uint64_t id,int64_t phase,void(*redraw)(void),void(*separated)(uint64_t)){struct pt_arr_clip c;if(!pt_arr_clip_by_id(id,&c))return 0;bridge_clip=id;bridge_separated=separated;return step_pattern_open(c.pattern,phase,redraw);}
int step_pattern_active(void){return bridge_active;}
void step_pattern_close(void){bridge_active=0;bridge_redraw=NULL;}
int step_pattern_button(unsigned code,int down,int shifted){(void)shifted;if(down)++bridge_down;else ++bridge_up;if(code==B1&&down)bridge_active=0;return 1;}
int step_pattern_control(unsigned cc,unsigned value,int shifted){(void)cc;(void)value;(void)shifted;++bridge_controls;if(bridge_redraw)bridge_redraw();return 1;}
int step_pattern_pad(unsigned pad,int shifted){assert(pad==3&&shifted);++bridge_pads;return 1;}
int step_pattern_paint(void*g,int shifted){(void)g;(void)shifted;++bridge_paints;return bridge_active;}
static FILE*draw_trace;
static uint32_t trace_ink;static float trace_size;
static int drawn_menu_rows,thumb_y,thumb_h,grid_probe,grid_lines_seen;
static unsigned char grid_positions[320];
static int grid_value_seen,swatch_probe,swatches_drawn;
static unsigned preview_note_probe,preview_note_count;static int preview_note_y[16],preview_note_w[16];
static unsigned missing_labels;
static unsigned title_probe,title_count,audio_paint_probe,audio_footer_count,audio_envelope_count,audio_saved_count;
static unsigned track_mute_red,track_solo_green;
static char b_labels[3][40],curve_k_labels[3][40],curve_k_values[3][40];
static int curve_wave_probe,curve_wave_left;
static unsigned inline_neighbor_probe,inline_neighbors;
static unsigned loop_probe,loop_fills;static unsigned char loop_boundaries[320];
static void ink(void*g,uint32_t c){(void)g;trace_ink=c;}
static void box(void*g,int x,int y,int w,int h){(void)g;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);if(curve_wave_probe&&trace_ink==0xff6ecfeau&&w==1&&x<curve_wave_left)curve_wave_left=x;if(audio_paint_probe&&trace_ink==0xffffc247u&&w==1&&h==1&&y>=66&&y<=170)++audio_envelope_count;if(loop_probe){if(trace_ink==0xff70c8dfu&&w==2&&y==47&&h==150)loop_boundaries[x]=1;if(trace_ink==0xff172c36u||trace_ink==0xff293c46u)++loop_fills;}if(swatch_probe&&w==12&&h==12&&x==12)++swatches_drawn;if(preview_note_probe){assert(preview_note_count<16);preview_note_y[preview_note_count]=y;preview_note_w[preview_note_count++]=w;}if(grid_probe&&w==1&&x>=72&&x<312){grid_positions[x]=1;++grid_lines_seen;}if(x==314&&trace_ink==0xffffc247u){thumb_y=y;thumb_h=h;}if(draw_trace)fprintf(draw_trace,"R %d %d %d %d %08x\n",x,y,w,h,trace_ink);}
static void font_make(uint64_t*f,int face,float size){(void)face;*f=0;trace_size=size;}
static void label(void*g,const uint64_t*s,int x,int y,int w,int h,int flags,int lines,float scale){
    (void)g;(void)s;(void)lines;(void)scale;if(!strcmp(drawn,"No audio"))++missing_labels;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);
    if(audio_paint_probe&&y==213&&h==11&&drawn[0]=='K')++audio_footer_count;
    if(audio_paint_probe&&strstr(drawn,"SAVED"))++audio_saved_count;
    if(x>=40&&x+w<=67&&y>=62&&y<196&&!strcmp(drawn,"M")&&trace_ink==0xffff4747u)++track_mute_red;

    if(x>=40&&x+w<=67&&y>=62&&y<196&&!strcmp(drawn,"S")&&trace_ink==0xff40d070u)++track_solo_green;
    if(title_probe&&x>=72&&(!strcmp(drawn,"Guitar phrase")||!strcmp(drawn,"Audio"))){assert(flags==0x24&&h==11&&x>=74);++title_count;}
    if(inline_neighbor_probe&&!strncmp(drawn,"Other",5))++inline_neighbors;
    if(y==4&&h==25&&(x==0||x==107||x==214))snprintf(b_labels[x==0?0:x==107?1:2],40,"%.39s",drawn);
    if((x==4||x==110||x==216)&&w==(x==216?100:98)){
        unsigned knob=(unsigned)(x-4)/106;
        if(y==213)snprintf(curve_k_labels[knob],40,"%.39s",drawn);
        if(y==225)snprintf(curve_k_values[knob],40,"%.39s",drawn);
    }
    if((x==11||x==25)&&y>=62&&y<194&&h==22)++drawn_menu_rows;
    if(x==110&&y==225&&!strcmp(drawn,"0.25 beat"))grid_value_seen=1;
    if(draw_trace)fprintf(draw_trace,"T %d %d %d %d %08x %.1f @%x %s\n",x,y,w,h,trace_ink,trace_size,flags,drawn);
}
static void press(unsigned code,int shifted){
    unsigned char e[16]={0};e[8]=(unsigned char)code;e[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,code,shifted,1));assert(song_ui_button(e,shifted));
    assert(song_ui_owns(PHONE_BUTTON,code,0,0));e[9]=0;assert(song_ui_button(e,0));
    assert(!song_ui_owns(PHONE_BUTTON,code,0,0));
}
static void turn(unsigned cc,unsigned value,int shifted){unsigned char e[16]={0};e[8]=(unsigned char)cc;e[9]=(unsigned char)value;assert(song_ui_owns(PHONE_CONTROLLER,cc,shifted,1));assert(song_ui_control_at(e,shifted));}
static void action(unsigned id){
    press(B3,0);assert(arrange_menu==1);
    unsigned order=0;while(order<(unsigned)ARRANGE_ORDER_COUNT&&arrange_order[order]!=(int)id)++order;
    assert(order<(unsigned)ARRANGE_ORDER_COUNT);
    unsigned group=0;while(group<ARRANGE_GROUP_COUNT-1&&order>=(unsigned)arrange_group_from[group+1])++group;
    int rows[ARRANGE_ORDER_COUNT+ARRANGE_GROUP_COUNT],n=arrange_action_rows(rows),pick=-1;
    if(!(arrange_groups_open&(1u<<group))){for(int i=0;i<n;++i)if(rows[i]==-1-(int)group)pick=i;
        assert(pick>=0);turn(DATA_ENCODER,(unsigned)(pick-arrange_pick)&127,0);press(B3,0);assert(arrange_menu==1);}
    n=arrange_action_rows(rows);pick=-1;for(int i=0;i<n;++i)if(rows[i]==(int)order)pick=i;
    assert(pick>=0);turn(DATA_ENCODER,(unsigned)(pick-arrange_pick)&127,0);press(B3,0);
}
int step_native_arrange_instrument(unsigned pad,struct pt_track_instrument*out,char*name,unsigned size){
 if(pad>=128||!out||!name||!size)return 0;
 memset(out,0,sizeof *out);strcpy(out->program,"program");out->pad=pad;snprintf(name,size,"Test sound %u",pad+1);return 1;
}
static void shot(void);
static void check_track_instrument(void){
 char first_label[96];arrange_instrument_label(0,first_label,sizeof first_label);assert(!strncmp(first_label,"Synth / create or edit",22));arrange_instrument_label(2,first_label,sizeof first_label);assert(!strncmp(first_label,"A01",3));arrange_instrument_label(129,first_label,sizeof first_label);assert(!strncmp(first_label,"H16",3));
 phase="track instrument routing";pt_reset();pt_expect_epoch(0);uint64_t row;assert(pt_arr_add_track("Keys",&row));
 arrange_epoch=pt_epoch();screen=screen_obj;atomic_store(&shown,1);atomic_store(&arrangement_editor,0);arrange_detached=0;atomic_store(&arrangement_active,0);arrange_open();arrange_row=0;
 uint64_t before=pt_serial();action(22);assert(arrange_menu==9&&arrange_pick==1);turn(DATA_ENCODER,17,0);assert(arrange_pick==18&&pt_serial()==before);shot();press(B1,0);assert(!arrange_menu&&pt_serial()==before);
 action(22);turn(DATA_ENCODER,17,0);press(B3,0);struct pt_track_instrument value;assert(!arrange_menu&&pt_arr_instrument(row,&value)&&value.pad==16&&!strcmp(value.program,"program"));
 press(MINUS,1);assert(pt_arr_instrument(row,&value)&&!value.program[0]);press(PLUS,1);assert(pt_arr_instrument(row,&value)&&value.pad==16);
 action(22);assert(arrange_pick==18);turn(K1,127,0);assert(arrange_pick==129);shot();turn(DATA_ENCODER,1,0);assert(arrange_pick==129);turn(DATA_ENCODER,127,0);assert(arrange_pick==128);
 assert(pt_arr_rename_track(row,"Changed"));before=pt_serial();press(B3,0);assert(arrange_menu==9&&pt_serial()==before);press(B1,0);
 action(22);arrange_pick=1;press(B3,0);assert(pt_arr_instrument(row,&value)&&!value.program[0]);
 transport_state=3;action(22);assert(arrange_menu!=9);transport_state=2;arrange_play_state=0;press(B1,0);
 action(22);arrange_pick=0;press(B3,0);assert(arrange_menu==10);uint64_t draft_serial=pt_serial();turn(K1,127,0);assert(arrange_synth_draft.output==8&&pt_serial()==draft_serial);turn(DATA_ENCODER,1,0);turn(K1,127,0);assert(arrange_synth_draft.parameters[0]==3);shot();press(B1,0);assert(pt_serial()==draft_serial);
 action(22);arrange_pick=0;press(B3,0);turn(K1,127,0);turn(DATA_ENCODER,1,0);turn(K1,127,0);press(B3,0);assert(!arrange_menu&&pt_arr_instrument(row,&value)&&value.synth&&value.output==8&&value.parameters[0]==3);press(MINUS,1);assert(pt_arr_instrument(row,&value)&&!value.synth);press(PLUS,1);assert(pt_arr_instrument(row,&value)&&value.synth);action(22);assert(arrange_pick==0);press(B1,0);pt_reset();pt_expect_epoch(0);
 puts("PASS track instrument UI: grouped action, cancel, encoder bounds, apply, Undo/Redo, stale dialog and running transport refusal; painter bounded");
}
static void shot(void){paint(screen_obj,(void*)0x10);}
static void check_automation_editor(void){
    arrange_close();pt_reset();pt_expect_epoch(0);
    transport_state=2;screen=screen_obj;atomic_store(&shown,1);arrange_open();
    arrange_cursor=0;
    action(32);assert(arrange_menu==ARRANGE_AUTO_MENU);
    shot();assert(!strcmp(b_labels[1],"Add point")&&!strcmp(b_labels[2],"LFO setup")&&!strcmp(b_labels[0],"Back"));
    uint64_t serial=pt_serial();
    press(B2,0);turn(0x11,127,0);turn(0x12,127,0);
    turn(DATA_ENCODER,1,1);press(B2,0);turn(0x11,0,0);
    assert(pt_serial()==serial&&arrange_auto_editor.count==2);
    shot();
    turn(K1,16,0);assert(arrange_auto_editor.lane==0&&arrange_auto_editor.dirty);
    press(B1,0);assert(!arrange_menu&&pt_serial()==serial+1&&!arrange_auto_editor.dirty);
    struct am_auto_point points[4];unsigned count;uint64_t generation,receipt;
    assert(pt_arr_auto_points(0,points,4,&count,&generation,&receipt)&&count==2&&
           points[0].value==6&&points[0].curve==AM_AUTO_STEP&&points[1].value==-INFINITY);
    action(32);turn(DATA_ENCODER,1,0);press(0x6f,0);turn(DATA_ENCODER,1,1);
    assert(arrange_auto_editor.points[1].tick==points[1].tick+1);
    press(0x09,0);assert(arrange_auto_editor.count==1);press(B1,1);
    assert(pt_serial()==serial+1&&pt_arr_auto_points(0,points,4,&count,&generation,&receipt)&&count==2);
    action(32);press(B1,0);assert(!arrange_menu&&pt_serial()==serial+1);
    action(32);press(B2,0);turn(0x11,1,0);
    --arrange_auto_editor.receipt;press(B1,0);
    assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_auto_editor.dirty&&pt_serial()==serial+1);
    press(B1,1);assert(!arrange_menu&&pt_serial()==serial+1);
    press(MINUS,1);assert(pt_arr_auto_points(0,points,4,&count,&generation,&receipt)&&!count);
    press(PLUS,1);assert(pt_arr_auto_points(0,points,4,&count,&generation,&receipt)&&count==2);
    action(32);turn(K1,127,0);assert(arrange_auto_editor.lane==15);
    press(B2,0);turn(0x11,127,0);press(B1,0);
    assert(pt_arr_auto_points(15,points,4,&count,&generation,&receipt)&&count==1&&points[0].value==1);
    assert(!arrange_menu);
    struct am_auto_plugin_target target={10,0,"AM Grain / Mix",AM_AUTO_EXTERNAL};
    assert(pt_arr_auto_arm()&&pt_arr_auto_plugin_record(&target,.5f,pt_epoch(),0,0)==1&&pt_arr_auto_finish()==1);
    action(32);turn(K1,127,0);assert(arrange_auto_editor.lane==AM_AUTO_MIX_LANES);
    shot();turn(0x11,127,0);press(B1,0);
    assert(pt_arr_auto_points(AM_AUTO_MIX_LANES,points,4,&count,&generation,&receipt)&&
           count==1&&points[0].value==1);
    assert(!arrange_menu);
    struct am_auto_plugin_target builtin={1,6,"AM Synth / Level",AM_AUTO_SYNTH};
    assert(pt_arr_auto_arm()&&pt_arr_auto_plugin_record(&builtin,.75f,pt_epoch(),0,0)==1&&pt_arr_auto_finish()==1);
    action(32);turn(K1,127,0);
    assert(arrange_auto_editor.lane==AM_AUTO_MIX_LANES+1&&arrange_auto_editor.plugin.kind==AM_AUTO_SYNTH);
    shot();turn(0x11,0,0);press(B1,0);
    assert(pt_arr_auto_points(AM_AUTO_MIX_LANES+1,points,4,&count,&generation,&receipt)&&
           count==1&&points[0].value==0);
    assert(!arrange_menu);
    /* The visibility action leaves Blocks/Tracks and the record arm independent. */
    assert(!arrange_auto_visible&&!arrange_track_focus);
    press(0x50,1);assert(pt_arr_auto_armed());shot();
    unsigned led;assert(song_ui_button_light(0x50,&led));
    float mix[AM_AUTO_TRACKS]={0};mix[1]=-.5f;
    assert(pt_arr_auto_record(AM_AUTO_PAN,2,mix,pt_epoch(),960,0)==1);
    mix[1]=.5f;assert(pt_arr_auto_record(AM_AUTO_PAN,2,mix,pt_epoch(),3840,0)==1);
    struct am_auto_plugin_target live={11,0,"AM Grain / Size",AM_AUTO_EXTERNAL};
    assert(pt_arr_auto_plugin_record(&live,.4f,pt_epoch(),960,0)==1);
    const unsigned lane=AM_AUTO_MIX_LANES+2;
    uint32_t recorded=pt_arr_auto_recorded_lanes();
    assert((recorded&(UINT32_C(1)<<lane))&&(recorded&(UINT32_C(1)<<(2+AM_AUTO_PAN))));
    assert(pt_arr_auto_plugin_count()==3&&pt_arr_auto_points(lane,points,4,&count,&generation,&receipt)&&count==1);
    press(0x50,1);assert(!pt_arr_auto_armed()&&!arrange_auto_visible&&arrange_auto_lane==lane);
    uint64_t track;
    assert(pt_arr_add_track("Test track",&track));
    serial=pt_serial();
    action(34);assert(arrange_auto_visible);shot();
    assert(!strcmp(b_labels[0],"Tracks")&&!strcmp(b_labels[2],"Actions"));
    turn(0x14,0,0);assert(arrange_top>0&&arrange_auto_selected==lane+1);shot();
    arrange_cursor=960;
    press(0x6f,0);assert(!arrange_menu&&arrange_auto_single);
    press(0x6f,0);assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_inline_editor&&arrange_auto_editor.lane==lane);
    press(B1,0);assert(!arrange_menu&&arrange_auto_selected==lane+1);
    struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
    assert(pt_arr_auto_plugin_values(pt_epoch(),live.instance,960,values)==1);
    press(0x2b,0);assert(pt_arr_auto_muted_curves()==(UINT32_C(1)<<lane)&&!pt_arr_auto_muted_lanes());
    assert(pt_arr_auto_plugin_values(pt_epoch(),live.instance,960,values)==0);
    assert(pt_arr_auto_points(lane,points,4,&count,&generation,&receipt)&&count==1);
    unsigned resets_before_erase=automation_reset_calls;
    serial=pt_serial();
    unsigned char erase[16]={0};erase[8]=0x09;erase[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x09,0,1)&&song_ui_button(erase,0));
    assert(song_ui_owns(PHONE_BUTTON,0x09,0,1)&&song_ui_button(erase,0));
    erase[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x09,0,0)&&song_ui_button(erase,0));
    assert(pt_serial()==serial+1&&!arrange_auto_selected&&automation_reset_calls==resets_before_erase);
    struct pt_arr_track kept;assert(pt_arr_track_at(0,&kept)&&kept.id==track);
    assert(!(pt_arr_auto_recorded_lanes()&(UINT32_C(1)<<lane))&&!pt_arr_auto_muted_lanes());
    assert(pt_arr_auto_points(lane,points,4,&count,&generation,&receipt)&&!count);
    assert(pt_arr_auto_plugin_values(pt_epoch(),live.instance,960,values)==0);
    press(MINUS,1);
    assert(pt_arr_auto_muted_curves()==(UINT32_C(1)<<lane)&&!pt_arr_auto_muted_lanes());
    assert(pt_arr_auto_points(lane,points,4,&count,&generation,&receipt)&&count==1);
    turn(0x14,0,0);assert(arrange_auto_selected==lane+1);
    press(0x2b,0);assert(!pt_arr_auto_muted_curves()&&pt_arr_auto_plugin_values(pt_epoch(),live.instance,960,values)==1);
    serial=pt_serial();
    turn(0x14,127,0);assert(!arrange_auto_selected&&!arrange_row);
    press(B1,0);assert(arrange_track_focus);shot();
    assert(!strcmp(b_labels[0],"Blocks")&&!strcmp(b_labels[2],"Actions"));
    turn(DATA_ENCODER,127,0);assert(!arrange_auto_selected&&!arrange_row);
    turn(DATA_ENCODER,1,0);assert(arrange_auto_selected==1);
    press(0x6f,0);assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_auto_editor.lane==0);
    press(B1,0);turn(0x14,127,0);
    press(B1,0);assert(!arrange_track_focus);
    turn(0x14,0,0);assert(arrange_auto_selected==lane+1);
    turn(0x14,127,0);assert(!arrange_auto_selected);
    arrange_auto_lane=lane;
    action(33);assert(arrange_menu==ARRANGE_AUTO_PICKER);shot();
    unsigned pick=0;while(pick<arrange_auto_picker_count&&arrange_auto_picker_lanes[pick]!=AM_AUTO_MIX_LANES)++pick;
    assert(pick<arrange_auto_picker_count&&arrange_auto_picker_points[AM_AUTO_MIX_LANES]==1);
    turn(DATA_ENCODER,(unsigned)(pick-arrange_auto_picker_index)&127,0);shot();
    assert(arrange_auto_lane==lane&&pt_serial()==serial);
    press(B3,0);assert(!arrange_menu&&arrange_auto_visible&&arrange_auto_lane==AM_AUTO_MIX_LANES&&pt_serial()==serial);
    action(32);assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_auto_editor.lane==AM_AUTO_MIX_LANES);
    press(B1,0);action(33);assert(arrange_menu==ARRANGE_AUTO_PICKER);
    assert(arrange_auto_picker_lanes[arrange_auto_picker_index]==AM_AUTO_MIX_LANES);
    automation_reset_refuse=1;press(0x09,0);
    assert(pt_serial()==serial&&pt_arr_auto_points(AM_AUTO_MIX_LANES,points,4,&count,&generation,&receipt)&&count==1);
    automation_reset_refuse=0;unsigned resets=automation_reset_calls;
    press(0x09,0);assert(pt_arr_auto_points(AM_AUTO_MIX_LANES,points,4,&count,&generation,&receipt)&&!count);
    assert(automation_reset_calls==resets+1&&automation_reset_lane==AM_AUTO_MIX_LANES&&automation_reset_target.instance==10);shot();
    press(B1,0);press(MINUS,1);assert(pt_arr_auto_points(AM_AUTO_MIX_LANES,points,4,&count,&generation,&receipt)&&count==1);
    action(32);assert(arrange_menu==ARRANGE_AUTO_MENU);turn(DATA_ENCODER,1,0);press(0x09,0);press(B1,0);
    assert(automation_reset_calls==resets+1&&pt_arr_auto_points(AM_AUTO_MIX_LANES,points,4,&count,&generation,&receipt)&&!count);
    assert(!arrange_menu);press(MINUS,1);assert(pt_arr_auto_points(AM_AUTO_MIX_LANES,points,4,&count,&generation,&receipt)&&count==1);
    serial=pt_serial();
    mixer_arrange_fixture=1;atomic_store(&arrange_return_available,1);atomic_store(&shown,0);
    press(0x50,1);assert(pt_arr_auto_armed());
    press(0x50,0);assert(pt_arr_auto_armed());
#ifdef MPC_MULTI_INPUT_STAGE4
    assert(!sample_record_ui_armed());
#endif
    press(0x50,1);assert(!pt_arr_auto_armed());
    atomic_store(&shown,1);atomic_store(&arrange_return_available,0);mixer_arrange_fixture=0;
    action(25);shot();action(34);assert(!arrange_auto_visible&&pt_serial()==serial);action(25);
    arrange_close();pt_reset();pt_expect_epoch(0);
    puts("PASS automation lane: live plugin points, Actions visibility, Blocks/Tracks, exact FX selection and editing");
    puts("PASS automation editor UI: grouped action, graph, add/select/move/delete, lane guard, Back saves and exits, Shift+Back discard, failed Save and Undo/Redo");
}
static int parameter_browser_fixture;
static const struct fx_catalog_entry test_instrument={.id=0x58000001,.name="Test Synth",.category="Instrument"};
const struct fx_catalog_entry *fx_catalog_find(uint32_t id){return id==test_instrument.id?&test_instrument:NULL;}
uint32_t am_external_snapshot_id(uint64_t state){return state==101||state==102?test_instrument.id:0;}
unsigned am_external_parameter_count(uint32_t id){return id==test_instrument.id?1:0;}
int am_external_automation_target(uint64_t state,unsigned index,float *value,float *base,struct am_auto_plugin_target *target){
    if(!am_external_snapshot_id(state)||index||!isfinite(*value))return 0;
    *base=.5f;*target=(struct am_auto_plugin_target){.instance=state,.parameter=index,.kind=AM_AUTO_EXTERNAL};
    snprintf(target->label,sizeof target->label,"Test Synth / Cutoff");return 1;
}

int sample_record_mix_snapshot(struct mixer_project *project,int *pending)
{
    if(!parameter_browser_fixture)return 0;
    memset(project,0,sizeof *project);
    *pending=0;
    project->track[1].fx.count=3;
    project->track[1].fx.stage[0].kind=FX_STAGE_EQ;
    project->track[1].fx.stage[0].eq.count=1;
    project->track[1].fx.stage[2].kind=FX_STAGE_EQ;
    project->track[1].fx.stage[2].eq.count=2;
    if(parameter_browser_fixture==2){
        project->external_instrument_count=2;
        project->external_instrument[0].id=1;project->external_instrument[0].state=101;
        project->external_instrument[1].id=0;project->external_instrument[1].state=102;
    }
    return 1;
}

static void browser_source(unsigned id)
{
    assert(arrange_targets.page==ARRANGE_TARGET_SOURCES);
    unsigned i=0;
    while(i<arrange_targets.count&&arrange_targets.items[i].parameter!=id)++i;
    assert(i<arrange_targets.count);
    turn(DATA_ENCODER,(unsigned)((int)i-(int)arrange_targets.index)&127,0);
    press(B3,0);
}

static void check_flex_editor(void){
    arrange_close();pt_reset();pt_expect_epoch(0);
    transport_state=2;screen=screen_obj;atomic_store(&shown,1);arrange_open();arrange_grid=240;
    const unsigned params[]={0,2,3,19,35,36,50};
    for(unsigned j=0;j<sizeof params/sizeof *params;j++){
        unsigned param=params[j];
        arrange_cursor=0;action(37);browser_source(ARRANGE_TARGET_FLEX);
        turn(DATA_ENCODER,((param?param-1:0)-arrange_targets.index)&127,0);
        assert(arrange_targets.items[arrange_targets.index].parameter==param);
        press(j%2?0x6f:B3,0);
        assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_auto_editor.plugin.kind==AM_AUTO_PERFORMANCE);
        assert(arrange_auto_editor.plugin.parameter==param);
        unsigned lane=arrange_auto_editor.lane;
        press(B2,0);turn(0x11,127,0);turn(DATA_ENCODER,2,0);press(B2,0);turn(0x11,0,0);
        assert(arrange_auto_editor.count==2);
        press(B1,0);assert(!arrange_menu);
        struct am_auto_point pts[8];unsigned n;uint64_t gen,serial;
        assert(pt_arr_auto_points(lane,pts,8,&n,&gen,&serial)&&n==2);
        assert(pts[0].value==1&&pts[1].value==0&&pts[1].tick==480);
        assert(pts[0].curve==(param?AM_AUTO_STEP:AM_AUTO_LINEAR));
        assert(arrange_auto_visible&&arrange_auto_selected==lane+1&&(arrange_auto_rows()&(UINT32_C(1)<<lane)));
        press(B2,0);assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_auto_editor.lane==lane);
        assert(arrange_auto_editor.cursor==480);
        turn(0x11,127,0);press(B1,0);
        assert(pt_arr_auto_points(lane,pts,8,&n,&gen,&serial)&&n==2&&pts[1].value==1);
    }
    puts("PASS Flex Beat Mix, Latch, Pattern, Mode and Gates: add, reveal, reopen and edit");
}
static void check_curve_tools(void){
    arrange_close();pt_reset();pt_expect_epoch(0);
    transport_state=2;screen=screen_obj;atomic_store(&shown,1);arrange_open();arrange_grid=240;
    struct am_auto_point points[AM_AUTO_POINT_LIMIT]={{0,-.5f,AM_AUTO_LINEAR},
        {240,0,AM_AUTO_LINEAR},{480,.5f,AM_AUTO_LINEAR},{1920,1,AM_AUTO_STEP}};
    unsigned lane=AM_AUTO_PAN;
    assert(pt_arr_auto_set(lane,points,4,pt_epoch(),pt_serial()));
    action(34);turn(0x14,0,0);assert(arrange_auto_selected==lane+1);
    arrange_cursor=0;press(0x6f,1);turn(DATA_ENCODER,2,0);press(0x6f,1);
    assert(arrange_curve_timeline.active&&arrange_curve_last(arrange_curve_timeline)==480);
    press(0x09,1);
    arrange_cursor=960;press(B2,1);
    unsigned count;uint64_t epoch,receipt;
    assert(pt_arr_auto_points(lane,points,AM_AUTO_POINT_LIMIT,&count,&epoch,&receipt)&&count==7&&points[3].tick==960);
    unsigned char repeat[16]={0};repeat[8]=0x0b;repeat[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(repeat,0));
    turn(DATA_ENCODER,1,0);
    assert(pt_serial()==receipt);
    repeat[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,0)&&song_ui_button(repeat,0));
    assert(pt_arr_auto_points(lane,points,AM_AUTO_POINT_LIMIT,&count,&epoch,&receipt)&&points[3].tick==1200);
    arrange_cursor=1320;press(0x4b,0);
    assert(pt_arr_auto_points(lane,points,AM_AUTO_POINT_LIMIT,&count,&epoch,&receipt)&&count==8&&points[4].tick==1320&&points[4].value==-.25f);
    press(B2,0);assert(arrange_menu==ARRANGE_AUTO_MENU);
    press(0x09,1);assert(arrange_curve_clipboard.count==3);
    turn(DATA_ENCODER,3,1);press(B2,1);
    assert(arrange_auto_editor.dirty&&arrange_auto_editor.count>8&&pt_serial()==receipt);
    press(B1,1);assert(!arrange_menu&&pt_serial()==receipt);
    parameter_browser_fixture=1;
    action(37);assert(arrange_menu==ARRANGE_AUTO_TARGETS&&arrange_targets.page==ARRANGE_TARGET_SOURCES);
    browser_source(1);
    assert(arrange_targets.page==ARRANGE_TARGET_SLOTS&&arrange_targets.count==3&&
        arrange_targets.items[0].parameter==0&&arrange_targets.items[1].parameter==1&&arrange_targets.items[2].parameter==3);
    turn(DATA_ENCODER,2,0);press(B3,0);
    assert(arrange_targets.page==ARRANGE_TARGET_PARAMETERS&&arrange_targets.slot==3&&arrange_targets.count==12);
    assert(arrange_targets.items[11].kind==AM_AUTO_FX_SWITCH&&!strcmp(arrange_targets.items[11].label,"B FX3 Bypass"));
    assert(!strcmp(arrange_targets.items[0].label,"B FX3 EQ / B1 Frequency"));
    turn(K1,127,0);assert(arrange_targets.index==0&&arrange_targets.slot==3);
    shot();press(B1,0);
    assert(arrange_targets.page==ARRANGE_TARGET_SLOTS&&arrange_targets.index==2);
    press(B2,0);browser_source(ARRANGE_TARGET_SYNTH);
    assert(arrange_targets.source==ARRANGE_TARGET_SYNTH&&arrange_targets.count>4);
    press(B1,0);press(B1,0);
    action(37);browser_source(ARRANGE_TARGET_FLEX);
    assert(arrange_targets.page==ARRANGE_TARGET_PARAMETERS&&arrange_targets.count==50&&
        arrange_targets.items[0].kind==AM_AUTO_PERFORMANCE&&arrange_targets.items[0].instance==1&&
        !strcmp(arrange_targets.items[0].label,"Flex Beat Mix")&&arrange_targets.items[49].parameter==50);
    press(B1,0);assert(arrange_targets.page==ARRANGE_TARGET_SOURCES);press(B1,0);
    action(37);browser_source(ARRANGE_TARGET_PADFX);
    assert(arrange_targets.page==ARRANGE_TARGET_PARAMETERS&&arrange_targets.count==80&&
        arrange_targets.items[0].instance==2&&arrange_targets.items[0].parameter==128&&
        am_auto_target_boolean(arrange_targets.items[1].kind,arrange_targets.items[1].parameter));
    press(B1,0);assert(arrange_targets.page==ARRANGE_TARGET_SOURCES);press(B1,0);
    parameter_browser_fixture=2;
    action(37);assert(arrange_targets.page==ARRANGE_TARGET_SOURCES);
    unsigned instruments=0;
    for(unsigned i=0;i<arrange_targets.count;++i)if(strstr(arrange_targets.items[i].label,"Instrument")){
        ++instruments;assert(!strcmp(arrange_targets.items[i].label,"Instrument / Test Synth"));
    }
    assert(instruments==1);
    browser_source(ARRANGE_TARGET_SYNTH);
    assert(arrange_targets.page==ARRANGE_TARGET_PARAMETERS&&arrange_targets.count==1&&arrange_targets.items[0].instance==102);
    press(B1,0);press(B1,0);
    parameter_browser_fixture=0;
    arrange_auto_lane=3;action(32);
    press(B3,1);assert(arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_TARGETS);
    assert(arrange_targets.items[arrange_targets.index].parameter==1);
    press(B3,0);press(B3,0);
    assert(arrange_targets.items[arrange_targets.index].parameter==3);
    press(B3,0);assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_lfo.lane==3);
    turn(K1,32,1);turn(K1,64,0);turn(0x11,64,0);
    const int64_t initial_end=arrange_lfo.region.end;
    turn(DATA_ENCODER,1,0);assert(arrange_lfo.region.end==initial_end+240);
    turn(DATA_ENCODER,1,1);assert(arrange_lfo.region.end==initial_end+241);
    turn(DATA_ENCODER,127,1);
    assert(arrange_lfo.region.shape==AM_AUTO_SQUARE&&arrange_lfo.region.phase==32);
    press(B1,0);assert(arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_TARGETS&&pt_serial()==receipt);
    shot();press(B3,0);
    assert(arrange_lfo.region.shape==AM_AUTO_SQUARE&&arrange_lfo.region.end==initial_end+240);
    press(B2,1);assert(arrange_menu==ARRANGE_AUTO_TARGETS&&pt_serial()==receipt);
    press(B3,0);shot();
    press(B3,0);assert(!arrange_lfo.active&&!arrange_auto_editor.dirty&&pt_serial()==receipt+1);
    struct am_auto_region regions[AM_AUTO_REGION_LIMIT];
    unsigned size;
    assert(pt_arr_auto_points(3,points,AM_AUTO_POINT_LIMIT,&count,&epoch,&receipt)&&!count);
    assert(pt_arr_auto_regions(3,regions,&size,epoch,receipt)&&size==1&&regions[0].phase==32);
    struct am_auto_mix mix[AM_AUTO_TRACKS];
    assert(pt_arr_auto_mix(epoch,regions[0].start,mix)&&(mix[1].mask&2)&&mix[1].value[1]>.49f);
    press(B3,1);assert(arrange_menu==ARRANGE_AUTO_TARGETS);
    press(B3,0);press(B3,0);press(B3,0);assert(arrange_lfo.region.phase==32);
    turn(K1,64,1);press(B3,0);
    assert(pt_arr_auto_mix(epoch,regions[0].start,mix)&&mix[1].value[1]<-.49f);
    press(B1,0);
    turn(0x14,0,0);assert(arrange_auto_selected==4);
    arrange_cursor=regions[0].start+240;press(0x4b,0);
    assert(pt_arr_auto_regions(3,regions,&size,epoch,pt_serial())&&size==2&&regions[1].offset==240);
    action(39);assert(pt_arr_auto_regions(3,regions,&size,epoch,pt_serial())&&size==3);
    const int64_t end=regions[2].end;
    arrange_cursor=regions[2].start;
    repeat[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(repeat,0));
    turn(DATA_ENCODER,1,0);
    repeat[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,0)&&song_ui_button(repeat,0));
    assert(pt_arr_auto_regions(3,regions,&size,epoch,pt_serial())&&regions[2].end==end+240);
    const int64_t copied_lfo=regions[2].start;
    press(0x09,1);assert(arrange_curve_clipboard.block);
    arrange_cursor=regions[2].end+240;press(B2,1);
    assert(pt_arr_auto_regions(3,regions,&size,epoch,pt_serial())&&size==4&&regions[3].kind==AM_AUTO_REGION_LFO);
    arrange_cursor=copied_lfo;
    action(40);
    assert(pt_arr_auto_points(3,points,AM_AUTO_POINT_LIMIT,&count,&epoch,&receipt)&&count>1);
    assert(pt_arr_auto_regions(3,regions,&size,epoch,receipt)&&regions[2].kind==AM_AUTO_REGION_POINTS);
    action(36);assert(pt_arr_auto_learning());
    struct am_auto_plugin_target target={17,5,"Plugin / Rate",AM_AUTO_EXTERNAL};
    assert(pt_arr_auto_learn_target(&target)&&!pt_arr_auto_learning());
    arrange_tick();assert(arrange_auto_lane==AM_AUTO_MIX_LANES);
    action(35);assert(arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_TARGETS);
    press(B3,0);assert(arrange_targets.items[arrange_targets.index].instance==17);
    press(B3,0);press(B3,0);
    assert(!arrange_menu&&pt_arr_auto_regions(AM_AUTO_MIX_LANES,regions,&size,epoch,pt_serial())&&size==1);

    const unsigned bulk=5;
    points[0]=(struct am_auto_point){10,-.5f,AM_AUTO_LINEAR};
    points[1]=(struct am_auto_point){230,0,AM_AUTO_LINEAR};
    points[2]=(struct am_auto_point){470,.5f,AM_AUTO_LINEAR};
    assert(pt_arr_auto_set(bulk,points,3,epoch,pt_serial()));
    arrange_auto_lane=bulk;arrange_cursor=0;action(32);
    press(0x6f,1);turn(DATA_ENCODER,2,1);press(0x6f,1);
    turn(0x11,127,0);
    assert(arrange_auto_editor.points[0].value==0&&arrange_auto_editor.points[2].value==1);
    press(0x4b,1);
    assert(arrange_auto_editor.points[0].tick==0&&arrange_auto_editor.points[2].tick==480);
    repeat[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x0b,1,1)&&song_ui_button(repeat,1));
    turn(DATA_ENCODER,2,0);
    repeat[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,0)&&song_ui_button(repeat,0));
    assert(arrange_auto_editor.points[1].tick==480&&arrange_auto_editor.points[2].tick==960);
    press(B1,0);assert(!arrange_menu);
    arrange_auto_selected=bulk+1;action(38);
    assert(pt_arr_auto_regions(bulk,regions,&size,epoch,pt_serial())&&size==1&&regions[0].end==961);
    const uint64_t before_lfo=pt_serial();
    action(35);browser_source(ARRANGE_TARGET_SYNTH);press(B3,0);
    assert(arrange_lfo.lane==ARRANGE_LFO_NEW_LANE&&pt_arr_auto_plugin_count()==1);
    press(B1,0);press(B2,0);press(B1,0);
    assert(arrange_menu==1&&!arrange_lfo.active&&pt_serial()==before_lfo);
    press(B1,0);
    action(35);browser_source(ARRANGE_TARGET_SYNTH);press(B3,0);press(B3,0);
    assert(!arrange_menu&&pt_serial()==before_lfo+1&&pt_arr_auto_plugin_count()==2);
    assert(pt_arr_auto_regions(AM_AUTO_MIX_LANES+1,regions,&size,epoch,pt_serial())&&size==1);
    assert(pt_history(-1)&&pt_arr_auto_plugin_count()==1);
    action(37);browser_source(ARRANGE_TARGET_SYNTH);press(B3,0);
    assert(arrange_menu==ARRANGE_AUTO_MENU&&arrange_auto_editor.plugin.kind==AM_AUTO_SYNTH);
    press(B1,0);arrange_close();pt_reset();pt_expect_epoch(0);
    puts("PASS automation blocks, guided LFO with Back and single Save LFO, parameter browser, range trim, snap and stretch");

}
static void check_lfo_editor_controls(void)
{
    arrange_close();pt_reset();pt_expect_epoch(0);
    transport_state=2;screen=screen_obj;atomic_store(&shown,1);arrange_open();arrange_grid=240;
    const unsigned lane=AM_AUTO_PAN;
    const struct am_auto_region lfo={0,960,AM_AUTO_REGION_LFO,AM_AUTO_SINE,960,0,0,64,64,0};
    const uint64_t epoch=pt_epoch();
    assert(pt_arr_auto_edit(lane,NULL,0,&lfo,1,epoch,pt_serial()));
    action(34);turn(0x14,0,0);assert(arrange_auto_selected==lane+1);
    press(B2,0);assert(arrange_menu==ARRANGE_AUTO_MENU);
    song_ui_shift_event(0);shot();
    assert(!strcmp(b_labels[1],"Length")&&!strcmp(curve_k_labels[0],"K1 Shape")&&
        !strcmp(curve_k_values[1],"50%")&&!strcmp(curve_k_values[2],"1/4"));
    song_ui_shift_event(1);shot();
    assert(!strcmp(b_labels[1],"Paste")&&!strcmp(b_labels[2],"LFO setup")&&
        !strcmp(curve_k_labels[0],"K1 Phase")&&!strcmp(curve_k_labels[2],"K3 Length"));
    song_ui_shift_event(0);

    const uint64_t receipt=pt_serial();
    turn(K1,64,0);turn(0x11,40,0);turn(0x12,20,0);
    assert(arrange_auto_editor.regions[0].shape==AM_AUTO_SQUARE&&
        arrange_auto_editor.regions[0].depth==40&&arrange_auto_editor.regions[0].period==480);
    press(B2,0);assert(arrange_auto_editor.resize);shot();assert(!strcmp(b_labels[1],"Cursor")&&!strcmp(b_labels[2],"LFO setup"));
    turn(DATA_ENCODER,1,0);turn(DATA_ENCODER,1,1);
    assert(arrange_auto_editor.regions[0].end==1201);
    press(B2,0);assert(!arrange_auto_editor.resize&&pt_serial()==receipt);

    arrange_auto_editor.span=3840;
    curve_wave_probe=1;curve_wave_left=320;shot();
    const int original_x=curve_wave_left;
    unsigned char repeat[16]={0};repeat[8]=0x0b;repeat[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(repeat,0));
    turn(DATA_ENCODER,4,0);
    curve_wave_left=320;shot();
    const int preview_x=curve_wave_left;
    assert(preview_x>original_x&&preview_x<320&&arrange_auto_editor.regions[0].start==0&&pt_serial()==receipt);
    repeat[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,0)&&song_ui_button(repeat,0));
    curve_wave_left=320;shot();curve_wave_probe=0;
    assert(curve_wave_left==preview_x&&arrange_auto_editor.regions[0].start==960&&pt_serial()==receipt);
    press(0x09,1);assert(arrange_curve_clipboard.block);
    turn(DATA_ENCODER,8,1);press(B2,1);
    assert(arrange_auto_editor.region_count==2&&arrange_auto_editor.regions[1].start==2880&&
        arrange_auto_editor.regions[1].end==4081&&arrange_auto_editor.regions[1].period==480);
    press(B3,1);assert(arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_TARGETS&&pt_serial()==receipt+1);
    /* Both editor changes and the chosen lane survive entering and leaving setup. */
    press(B1,0);assert(!arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_MENU&&!arrange_auto_editor.dirty);
    press(B3,0);assert(arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_TARGETS&&pt_serial()==receipt+1);
    press(B1,0);assert(!arrange_lfo.active&&arrange_menu==ARRANGE_AUTO_MENU);
    press(B1,0);
    struct am_auto_region regions[AM_AUTO_REGION_LIMIT];
    unsigned count=0;
    assert(pt_serial()==receipt+1&&pt_arr_auto_regions(lane,regions,&count,epoch,pt_serial())&&count==2);
    assert(!arrange_menu);arrange_close();pt_reset();pt_expect_epoch(0);
    puts("PASS LFO block editor: Shift labels, shape, rate, length by grid and tick, synchronous wave preview, copy and paste");
}

static void check_inline_block_editing(void)
{
    arrange_close();pt_reset();pt_expect_epoch(0);
    transport_state=2;screen=screen_obj;atomic_store(&shown,1);arrange_open();
    arrange_tempo_visible=0;arrange_grid=960;
    uint64_t row;
    const struct am_arrange_tempo_point tempo={0,120,AM_TEMPO_STEP};
    assert(pt_arr_tempo_set(&tempo,1,pt_epoch(),pt_serial()));
    assert(pt_arr_add_track("Audio",&row));
    for(unsigned i=0;i<8;++i){
        char name[16];snprintf(name,sizeof name,"Other%u",i);
        assert(pt_arr_add_track(name,&row));
    }
    struct pt_arrangement song;
    struct pt_arr_audio_take audio={.track=0,.length=3840,.frames=88200,.rate=44100,.sources=1};
    snprintf(audio.asset,sizeof audio.asset,"inline-audio.wav");
    uint64_t id;
    assert(pt_arr_info(&song)&&pt_arr_import_audio(&audio,pt_epoch(),song.revision,&id));
    arrange_cursor=arrange_left=arrange_row=arrange_top=0;
    arrange_selected=id;
    turn(0x14,0,1);assert(arrange_rows==10);
    inline_neighbor_probe=1;inline_neighbors=0;shot();
    assert(inline_neighbors==8&&!strcmp(b_labels[1],"Edit"));
    press(B2,0);
    assert(arrange_inline_editor&&arrange_menu==19);
    inline_neighbors=0;shot();assert(inline_neighbors==8&&!strcmp(b_labels[1],"Tab >"));
    turn(0x14,127,1);assert(arrange_rows==1&&arrange_inline_editor&&arrange_menu==19);
    inline_neighbors=0;shot();assert(inline_neighbors==0);
    turn(0x14,113,1);assert(arrange_rows==2);
    inline_neighbors=0;shot();assert(inline_neighbors==1);
    turn(0x14,0,1);assert(arrange_rows==10);
    press(B2,0);assert(audio_edit_tab==1);
    turn(DATA_ENCODER,2,0);assert(audio_edit_draft.fade_in==882);
    press(B3,0);
    struct pt_audio_edit saved;
    assert(!arrange_menu&&!arrange_inline_editor&&pt_arr_audio_parameters(id,&saved)&&saved.fade_in==882);

    const unsigned lane=AM_AUTO_PAN;
    const struct am_auto_point point={0,0,AM_AUTO_STEP};
    const struct am_auto_region lfo={3840,5760,AM_AUTO_REGION_LFO,AM_AUTO_SINE,960,0,0,64,64,0};
    assert(pt_arr_auto_edit(lane,&point,1,&lfo,1,pt_epoch(),pt_serial()));
    action(34);turn(0x14,0,0);
    assert(arrange_auto_selected==lane+1);
    arrange_cursor=0;
    press(B2,0);assert(!arrange_inline_editor&&arrange_menu==ARRANGE_AUTO_MENU);
    press(B1,0);
    press(0x6f,0);assert(!arrange_menu&&arrange_auto_single);
    press(0x6f,0);assert(arrange_inline_editor&&arrange_menu==ARRANGE_AUTO_MENU);
    inline_neighbors=0;shot();
    assert(inline_neighbors==8&&!strcmp(curve_k_labels[0],"K1 Zoom")&&!strcmp(b_labels[1],"Add point"));
    turn(0x14,127,1);assert(arrange_rows==1&&arrange_inline_editor);
    inline_neighbors=0;shot();assert(inline_neighbors==0);
    turn(0x14,0,1);assert(arrange_rows==10);
    turn(0x11,127,0);
    assert(arrange_auto_editor.dirty&&arrange_auto_editor.points[0].value==1.f);
    turn(DATA_ENCODER,4,1);
    inline_neighbors=0;shot();
    assert(inline_neighbors==8&&!strcmp(curve_k_labels[0],"K1 Shape")&&!strcmp(b_labels[1],"Length"));
    turn(K1,64,0);assert(arrange_auto_editor.regions[0].shape==AM_AUTO_SQUARE);
    press(B2,0);turn(DATA_ENCODER,1,0);press(B1,0);
    assert(!arrange_menu&&!arrange_inline_editor&&!arrange_auto_editor.dirty);
    struct am_auto_region regions[AM_AUTO_REGION_LIMIT];
    struct am_auto_point points[AM_AUTO_POINT_LIMIT];
    uint64_t epoch,receipt;unsigned count;
    assert(pt_arr_auto_points(lane,points,AM_AUTO_POINT_LIMIT,&count,&epoch,&receipt)&&count==1&&points[0].value==1.f);
    assert(pt_arr_auto_regions(lane,regions,&count,epoch,receipt)&&count==1&&
        regions[0].shape==AM_AUTO_SQUARE&&regions[0].end==6720);
    assert(!arrange_menu&&!arrange_inline_editor);
    arrange_cursor=3840;press(0x6f,0);
    assert(!arrange_menu&&arrange_auto_item_count==1&&arrange_auto_items[0].kind);
    arrange_cursor=0;turn(0x14,127,0);press(0x6f,1);
    assert(arrange_multi_count==1&&arrange_multi[0]==id&&arrange_auto_item_count==1);
    turn(0x14,0,0);arrange_cursor=3840;press(0x6f,1);
    assert(!arrange_auto_item_count&&arrange_multi_count==1);
    press(0x6f,1);assert(arrange_auto_item_count==1&&arrange_multi_count==1);
    turn(0x14,127,0);arrange_cursor=0;press(0x6f,0);assert(!arrange_auto_item_count&&arrange_selected==id);
    turn(0x14,0,0);arrange_cursor=3840;press(0x6f,1);
    assert(arrange_auto_item_count==1&&arrange_multi_count==1);
    /* DATA hold works in both directions across automation and ordinary rows. */
    unsigned char data[16]={0};data[8]=0x6f;data[9]=1;
    arrange_cursor=3840;
    assert(song_ui_owns(PHONE_BUTTON,0x6f,0,1)&&song_ui_button(data,0));
    turn(DATA_ENCODER,1,0);assert(arrange_range&&arrange_data_held);
    data[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x6f,0,0)&&song_ui_button(data,0));
    assert(arrange_auto_item_count==1&&!arrange_multi_count&&arrange_auto_items[0].kind);
    arrange_cursor=3840;data[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x6f,0,1)&&song_ui_button(data,0));
    turn(DATA_ENCODER,124,0);turn(0x14,127,0);assert(arrange_range&&arrange_data_held);
    data[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x6f,0,0)&&song_ui_button(data,0));
    assert(arrange_multi_count==1&&arrange_multi[0]==id&&arrange_auto_item_count==2);
    arrange_cursor=0;data[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x6f,0,1)&&song_ui_button(data,0));
    turn(DATA_ENCODER,4,0);turn(0x14,0,0);assert(arrange_range&&arrange_data_held);
    data[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x6f,0,0)&&song_ui_button(data,0));
    assert(arrange_multi_count==1&&arrange_auto_item_count==2);
    inline_neighbor_probe=0;arrange_close();pt_reset();pt_expect_epoch(0);
    puts("PASS Blocks inline edit: zoom 1-10 rows, neighboring tracks, audio tabs, points and LFO draft and save, mixed rectangle in both directions");
}

static void check_inline_audio_placement(void)
{
    arrange_close();pt_reset();pt_expect_epoch(0);
    transport_state=2;screen=screen_obj;atomic_store(&shown,1);arrange_open();
    arrange_grid=240;arrange_rows=4;arrange_tempo_visible=0;
    const struct am_arrange_tempo_point tempo={0,120,AM_TEMPO_STEP};
    assert(pt_arr_tempo_set(&tempo,1,pt_epoch(),pt_serial()));
    uint64_t track,neighbor,first,second;
    assert(pt_arr_add_track("Audio",&track)&&pt_arr_add_track("Other",&neighbor));
    struct pt_arrangement song;
    struct pt_arr_audio_take take={.track=0,.length=3840,.frames=88200,.rate=44100,.sources=1};
    snprintf(take.asset,sizeof take.asset,"position-a.wav");
    assert(pt_arr_info(&song)&&pt_arr_import_audio(&take,pt_epoch(),song.revision,&first));
    assert(pt_arr_info(&song)&&pt_arr_edit_audio_clip(first,track,480,1920,480,song.revision));
    take.start=3000;
    snprintf(take.asset,sizeof take.asset,"position-b.wav");
    assert(pt_arr_info(&song)&&pt_arr_import_audio(&take,pt_epoch(),song.revision,&second));
    arrange_cursor=480;arrange_row=0;arrange_selected=first;
    press(B2,0);assert(arrange_inline_editor&&audio_edit_offset==480);
    press(B1,0);assert(audio_edit_tab==AUDIO_POSITION_TAB);
    const uint64_t receipt=pt_serial();
    turn(DATA_ENCODER,5,0);turn(DATA_ENCODER,1,1);
    press(0x6f,0);turn(DATA_ENCODER,1,0);
    assert(audio_edit_start==1681&&audio_edit_offset==720&&audio_edit_length==1920&&pt_serial()==receipt);
    inline_neighbor_probe=1;inline_neighbors=0;shot();assert(inline_neighbors==1);
    press(B3,0);
    struct pt_arr_clip clip;
    assert(pt_serial()==receipt+1&&pt_arr_clip_by_id(first,&clip)&&clip.start==1681&&clip.offset==720&&clip.length==1920);
    press(MINUS,1);
    assert(pt_arr_clip_by_id(first,&clip)&&clip.start==480&&clip.offset==480&&clip.length==1920);
    press(PLUS,1);
    arrange_cursor=3100;press(0x6f,0);
    assert(arrange_overlap_inline&&arrange_menu==21&&arrange_overlap_count==2);
    turn(DATA_ENCODER,1,0);inline_neighbors=0;shot();assert(inline_neighbors==1);
    press(B2,0);assert(arrange_menu==19&&arrange_inline_editor&&audio_edit_clip.id==second);
    press(B3,0);
    const uint64_t selection_receipt=pt_serial();
    arrange_multi[0]=first;arrange_multi[1]=second;arrange_multi_count=2;
    press(B3,1);assert(arrange_join_inline()&&arrange_join_count==2&&arrange_render_from==1681);
    inline_neighbors=0;shot();assert(inline_neighbors==1&&!strcmp(b_labels[2],"Combine"));
    press(B1,0);assert(!arrange_menu&&pt_serial()==selection_receipt);
    inline_neighbor_probe=0;arrange_close();pt_reset();pt_expect_epoch(0);
    puts("PASS inline audio placement: grid and fine move, fixed-length slip, Undo, layer selection and Combine on the timeline");
}

static void check_row_and_point_gestures(void)
{
    arrange_close();pt_reset();pt_expect_epoch(0);
    transport_state=2;screen=screen_obj;atomic_store(&shown,1);arrange_open();arrange_grid=240;
    uint64_t first,second,epoch=pt_epoch();
    assert(pt_arr_add_track("First",&first)&&pt_arr_add_track("Second",&second));
    const unsigned lane=AM_AUTO_PAN;
    const struct am_auto_point curve[]={{0,0,AM_AUTO_LINEAR},{240,.3f,AM_AUTO_LINEAR},{480,.5f,AM_AUTO_STEP}};
    const struct am_auto_region blocks[]={
        {960,1440,AM_AUTO_REGION_LFO,AM_AUTO_SQUARE,240,0,0,64,64,0},
        {1920,2400,AM_AUTO_REGION_LFO,AM_AUTO_SINE,240,0,0,64,64,0}
    };
    assert(pt_arr_auto_edit(lane,curve,3,blocks,2,epoch,pt_serial()));
    action(34);turn(0x14,0,0);assert(arrange_auto_selected==lane+1);
    arrange_cursor=960;press(0x2b,0);
    struct am_auto_region saved[AM_AUTO_REGION_LIMIT];
    unsigned count=0;
    assert(pt_arr_auto_regions(lane,saved,&count,epoch,pt_serial())&&count==2&&saved[0].muted&&!saved[1].muted);
    struct am_auto_mix output[AM_AUTO_TRACKS];
    assert(pt_arr_auto_mix(epoch,1000,output)&&!output[0].mask);
    assert(pt_arr_auto_mix(epoch,2000,output)&&(output[0].mask&(1u<<AM_AUTO_PAN)));
    press(0x09,0);
    assert(pt_arr_auto_regions(lane,saved,&count,epoch,pt_serial())&&count==1&&saved[0].start==1920);

    press(B1,0);assert(arrange_track_focus&&arrange_auto_selected==lane+1);
    unsigned char repeat[16]={0};repeat[8]=0x0b;repeat[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(repeat,0));
    turn(DATA_ENCODER,127,0);
    repeat[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,0)&&song_ui_button(repeat,0));
    int rows[AM_ARRANGE_ROW_LIMIT+3];
    assert(arrange_row_list(rows,2,2)==3&&rows[0]==0&&rows[1]==~(int)lane&&rows[2]==1);
    press(0x2b,0);assert(pt_arr_auto_muted_lanes()&(UINT32_C(1)<<lane));
    press(0x2b,0);assert(!pt_arr_auto_muted_lanes());
    press(0x09,0);assert(!pt_arr_auto_recorded_lanes());
    press(MINUS,1);assert(pt_arr_auto_recorded_lanes()&(UINT32_C(1)<<lane));
    assert(arrange_row_list(rows,2,2)==3&&rows[1]==~(int)lane);
    press(B1,0);assert(!arrange_track_focus);
    arrange_select_row(1,2);arrange_cursor=0;press(B2,0);
    assert(arrange_menu==ARRANGE_AUTO_MENU);
    unsigned char data[16]={0};data[8]=0x6f;data[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x6f,1,1)&&song_ui_button(data,1));
    turn(DATA_ENCODER,1,1);
    data[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x6f,0,0)&&song_ui_button(data,0));
    assert(arrange_auto_editor.range.active&&!arrange_auto_editor.range.extending);
    assert(arrange_curve_first(arrange_auto_editor.range)==0&&arrange_curve_last(arrange_auto_editor.range)==240);
    press(0x09,1);assert(arrange_curve_clipboard.count==2);
    repeat[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(repeat,0));
    turn(DATA_ENCODER,1,1);
    repeat[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,0)&&song_ui_button(repeat,0));
    assert(arrange_auto_editor.points[0].tick==1&&arrange_auto_editor.points[1].tick==241);
    press(0x09,0);assert(arrange_auto_editor.count==1&&arrange_auto_editor.points[0].tick==480);
    press(B1,0);assert(!arrange_menu);
    arrange_close();pt_reset();pt_expect_epoch(0);
    puts("PASS automation row ordering, Blocks versus Tracks mute and erase, held DATA point selection, copy, move and delete");
}

#include "check_arrange_pitch_preview.inc"
#include "check_arrange_track_focus.inc"
int main(int argc,char**argv){
    char row_text[48];
    arrange_row_title("Synth MIDI 4",50,row_text);assert(!strcmp(row_text,"Synth"));
    arrange_row_title("Pads MIDI 32",50,row_text);assert(!strcmp(row_text,"Pads"));
    arrange_row_title("Басовый",29,row_text);assert(!strcmp(row_text,"Бас"));
    arrange_row_title("Bass 02",50,row_text);assert(!strcmp(row_text,"Bass 02"));
    struct pt_arr_track test_row={.synth_slot=2};
    arrange_row_source(&test_row,row_text,sizeof row_text);assert(!strcmp(row_text,"Synth 2"));
    arrange_stack_count=2;arrange_stack_clips[0].audio=1;arrange_stack_clips[1].audio=0;
    arrange_row_source(&test_row,row_text,sizeof row_text);assert(!strcmp(row_text,"Audio + MIDI"));
    arrange_stack_count=0;arrange_stack_clips[0].audio=0;
    assert(argc==3||argc==4);assert(!sequential_main(2,argv));
    screen=screen_obj;atomic_store(&shown,1);pt_init(elf_image);
    if(argc==4&&!strcmp(argv[3],"--automation-only")){
        stub(0x102d5e0,ink);stub(0x102e000,box);stub(0x1082810,font_make);stub(0x10817b0,label);
        draw_trace=fopen(argv[2],"w");assert(draw_trace);
        check_automation_editor();check_flex_editor();check_curve_tools();check_lfo_editor_controls();check_inline_block_editing();check_inline_audio_placement();check_row_and_point_gestures();
        fclose(draw_trace);return 0;
    }
    /* No native model commands, DSP preparation or forwarded input on entry/cancel. */
    arrange_open();int export_before=ops;uint64_t export_serial=pt_serial();
    press(B1,1);
    assert(atomic_load(&export_menu_active)&&!atomic_load(&arrangement_active));
    assert(arrange_export_requested&&!arrange_export_pending&&!arrange_play_state);
    assert(ops==export_before&&pt_serial()==export_serial&&!export_render_calls);
    press(B1,0);
    assert(!arrange_export_requested&&!arrange_export_pending&&!atomic_load(&export_menu_active));
    assert(ops==export_before&&pt_serial()==export_serial);
    puts("PASS Export entry/Cancel is read-only: no native Song/Sequence/DSP preparation");
    /* Own naming panel: no render until final name confirmation. */
    arrange_open();press(B1,1);unsigned char confirm_export[16]={0};confirm_export[8]=B3;confirm_export[9]=1;
    assert(!arrange_export_confirm(confirm_export)&&arrange_menu==7&&arrange_name_kind==4&&!export_render_calls);
    arrange_export_name_save("Song");assert(arrange_export_pending==1);arrange_export_continue();
    assert(export_render_calls==1&&!export_audio_mode&&!arrange_export_pending);
    export_render_result=-3;arrange_export_name_save("Song");arrange_export_continue();
    assert(arrange_export_pending==1&&!arrange_play_state&&!export_audio_mode);
    arrange_export_cancel();assert(!arrange_play_state&&!export_audio_mode&&!arrange_export_requested&&!arrange_export_pending);
    export_render_result=1;arrange_export_name_save("Song");arrange_export_continue();
    assert(arrange_export_pending==2&&private_export_submits==1&&export_audio_mode==2);
    private_export_state=3;arrange_export_continue();assert(!arrange_export_pending&&!export_audio_mode);
    assert(ops==export_before&&pt_serial()==export_serial);
    puts("PASS private Export UI: chooser/name read-only, prepare only after name, async Cancel, submit/completion, no native Song mutation");
    export_render_result=-1;atomic_store(&export_menu_active,0);arrange_close();
    int mapping[128],outputs[128];for(int i=0;i<128;++i){mapping[i]=i;outputs[i]=0;}
    struct pr_note notes[2]={0};
    for(unsigned i=0;i<2;++i){notes[i].sound=36;notes[i].event.type=3;notes[i].event.time=i*3840;float v=.8f;memcpy(notes[i].event.data,&v,4);int64_t gate=10000;memcpy(notes[i].event.data+24,&gate,8);notes[i].event.data[32]=36;notes[i].event.data[34]=100;}
    assert(pt_capture(notes,2,7680,1,"song-ui-program",mapping,outputs,0)&&pt_count()==1);
    int original_ops=ops,original_steps=step_count;unsigned char source[sizeof steps];memcpy(source,steps,sizeof steps);
    phase="Arrange navigation while native Sample/Seq transport runs";
    transport_state=3;unsigned quick_before=quick_paints;uint64_t quick_serial=pt_serial();paint(screen_obj,(void*)0x10);assert(atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active));
    assert(quick_paints==quick_before+1&&song_ui_quick_available());
    arrange_menu=1;assert(!song_ui_quick_available());arrange_menu=0;
    atomic_store(&arrangement_editor,1);assert(!song_ui_quick_available());atomic_store(&arrangement_editor,0);
    atomic_store(&arrange_naming,1);assert(!song_ui_quick_available());atomic_store(&arrange_naming,0);
    atomic_store(&arrange_source_picking,1);assert(!song_ui_quick_available());atomic_store(&arrange_source_picking,0);
    assert(song_ui_quick_available()&&transport_state==3&&pt_serial()==quick_serial);
    assert(!arrange_play_state&&!arrange_own&&transport_state==3&&ops==original_ops&&step_count==original_steps&&!memcmp(source,steps,sizeof steps));
    arrange_close();transport_state=3;press(B3,0);assert(atomic_load(&arrangement_active)&&arrange_menu==1&&!arrange_play_state&&!arrange_own&&transport_state==3);press(B1,0);
    arrange_close();transport_state=3;song_ui_tick();assert(atomic_load(&arrangement_active)&&transport_state==3&&!arrange_play_state&&!arrange_own);
    arrange_close();transport_state=7;paint(screen_obj,(void*)0x10);assert(!atomic_load(&arrangement_active));press(B3,0);assert(!atomic_load(&arrangement_active)&&transport_state==7);
    transport_state=2;song_ui_tick();paint(screen_obj,(void*)0x10);assert(atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active)&&song_menu_items()==export_items());
    puts("PASS native Sample/Seq Play enters Arrange via paint/button/tick without Stop or Song edits; native recording still guarded; Arrange transport not started");
    phase="Arrange Play requests an asynchronous takeover from Seq";
    unsigned native_calls=own_calls,stops=native_stop_requests;
    uint64_t native_receipt=pt_serial();own_test=1;transport_state=7;
    press(0x52,0);assert(native_stop_requests==stops&&!arrange_switch_kind&&own_calls==native_calls);
    transport_state=3;arrange_cursor=960;press(0x52,1);
    assert(native_stop_requests==stops+1&&arrange_switch_kind==ARRANGE_SWITCH_TO_ARRANGE);
    press(0x52,0);song_ui_tick();
    assert(native_stop_requests==stops+1&&!arrange_play_state&&!arrange_own&&own_calls==native_calls);
    transport_state=0;song_ui_tick();assert(arrange_switch_kind==ARRANGE_SWITCH_TO_ARRANGE&&own_calls==native_calls);
    transport_state=2;arrange_cursor=1920;song_ui_tick();
    assert(own_calls==native_calls+1&&arrange_own&&arrange_play_state&&own_at==960&&!arrange_switch_kind);
    arrange_own=0;arrange_play_state=0;own_status=0;
    transport_state=3;press(0x52,0);press(0x51,0);transport_state=2;song_ui_tick();
    assert(native_stop_requests==stops+2&&!arrange_switch_kind&&own_calls==native_calls+1);
    transport_state=3;press(0x52,0);screen=NULL;song_ui_tick();
    assert(!arrange_switch_kind&&atomic_load(&arrangement_active));
    transport_state=2;screen=screen_obj;song_ui_tick();assert(own_calls==native_calls+1&&!arrange_play_state);
    transport_state=3;press(0x52,0);transport_state=2;song_ui_tick();
    assert(native_stop_requests==stops+4&&own_calls==native_calls+2&&own_at==0);
    arrange_cursor=0;arrange_own=0;arrange_play_state=0;own_status=own_test=0;own_calls=native_calls;atomic_store(&arrange_transport_claim,0);
    assert(pt_serial()==native_receipt&&ops==original_ops&&step_count==original_steps&&!memcmp(source,steps,sizeof steps));
    puts("PASS Seq to Arrange handoff: Play and Shift+Play wait for confirmed Stop, no duplicate requests, native recording protected, Stop and navigation cancel");

    stub(0x102d5e0,ink);stub(0x102e000,box);stub(0x1082810,font_make);stub(0x10817b0,label);
    draw_trace=fopen(argv[2],"w");assert(draw_trace);shot();
    assert(!strcmp(b_labels[0],"Tracks")&&strstr(b_labels[1],"Follow")&&!strcmp(b_labels[2],"Actions"));
    atomic_store(&export_shift,1);shot();assert(!strcmp(b_labels[0],"Export")&&strstr(b_labels[1],"Range")&&!strcmp(b_labels[2],"New block"));atomic_store(&export_shift,0);
    press(B3,0);assert(arrange_menu==1);press(B1,1);assert(!arrange_menu&&atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active));
    puts("PASS Song B buttons: Mixer/Follow/Actions, Shift Export/Range/New block, menu Shift+B1 cancels without exporting");

    action(0);struct pt_arrangement a;assert(pt_arr_info(&a)&&a.tracks==1);
    action(1);assert(arrange_menu==11);press(B2,0);assert(arrange_menu==12);turn(DATA_ENCODER,LIB_LINK,0);press(B3,0);assert(pt_arr_info(&a)&&a.clips==1&&arrange_selected);shot();
    phase="Chop inside pinned block, paired edges, shared history";
    turn(DATA_ENCODER,3,0);assert(arrange_cursor==2880);shot();press(0x4b,0);assert(pt_arr_info(&a)&&a.clips==2);shot();
    struct pt_arr_clip right,left;assert(arrange_clip(arrange_selected,&right)&&right.start==2880&&right.offset==2880&&right.length==4800);
    assert(pt_arr_clip_at(0,&left)&&left.start==0&&left.length==2880&&left.offset==0&&left.length+right.length==7680&&left.pattern==right.pattern);
    struct pt_entry source_pattern;struct pr_note unchanged_notes[2];
    assert(pt_info(0,&source_pattern)&&source_pattern.length==7680&&source_pattern.count==2&&pt_notes(0,unchanged_notes,2,NULL)==2);
    for(unsigned i=0;i<2;++i)assert(!memcmp(&unchanged_notes[i].event,&notes[i].event,sizeof(struct step_event)));
    puts("CHOP_LENGTHS source=7680 left=2880 right=4800 right_offset=2880; source pattern unchanged");
    phase="Song handoff uses source phase and restores the same cursor/block";
    int64_t held_cursor=arrange_cursor,held_left=arrange_left;int held_row=arrange_row;uint64_t held_block=arrange_selected,held_ticket=song_ui_ticket();
    action(13);
    assert(atomic_load(&arrangement_editor)&&bridge_id==right.pattern&&bridge_phase==2880);
    assert(song_ui_pattern_pads()&&!song_ui_pads_active());song_ui_pattern_pad(3,1,held_ticket);assert(!bridge_pads);song_ui_pattern_pad(3,1,song_ui_ticket());assert(bridge_pads==1);
    unsigned char old_movement[16]={0};old_movement[8]=DATA_ENCODER;old_movement[9]=1;
    assert(song_ui_control_ticket(old_movement,0,held_ticket)&&!bridge_controls);
    turn(DATA_ENCODER,1,0);press(0x6f,0);press(B2,0);assert(bridge_controls==1&&bridge_down==2&&bridge_up==3&&!arrange_menu);
    paint(screen_obj,(void*)0x10);assert(bridge_paints==1);
    press(B1,0);assert(!atomic_load(&arrangement_editor)&&!bridge_active);
    assert(!song_ui_pattern_pads()&&song_ui_pads_active());song_ui_pattern_pad(3,1,song_ui_ticket());assert(bridge_pads==1);
    assert(arrange_cursor==held_cursor&&arrange_left==held_left&&arrange_row==held_row&&arrange_selected==held_block);
    press(MINUS,1);assert(pt_arr_info(&a)&&a.clips==1);press(PLUS,1);assert(pt_arr_info(&a)&&a.clips==2);
    press(0x6f,0);turn(DATA_ENCODER,125,0);assert(arrange_cursor==0);press(0x6f,0);action(7);assert(arrange_menu==20);press(B3,0);assert(pt_arr_info(&a)&&a.clips==1);shot();
    phase="Copy reference to second track and non-destructive rejected overlap";
    action(2);action(0);assert(arrange_row==1);turn(DATA_ENCODER,8,0);action(3);assert(pt_arr_info(&a)&&a.clips==2&&pt_count()==2);shot();
    uint64_t revision=a.revision;action(3);assert(pt_arr_info(&a)&&a.revision==revision&&a.clips==2);press(B1,0);
    action(8);struct pt_arr_track t;assert(pt_arr_track_at(1,&t)&&t.muted);action(9);assert(pt_arr_track_at(1,&t)&&t.solo);
    phase="Zoom/scroll, boundary Chop refused, delete requires confirmation";
    int64_t before_span=arrange_span;turn(DATA_ENCODER,1,1);assert(arrange_span<before_span);turn(0x14,127,1);assert(arrange_rows==1);
    turn(0x12,127,0);shot();press(0x4b,0);assert(pt_arr_info(&a)&&a.clips==2);
    action(10);assert(arrange_menu==3);press(B1,0);assert(pt_arr_info(&a)&&a.clips==2);
    action(10);press(B3,0);assert(pt_arr_info(&a)&&a.clips==1);press(MINUS,1);assert(pt_arr_info(&a)&&a.clips==2);
    phase="Fader follows screen direction; six filled menu rows and visible scrollbar endpoints";
    turn(0x14,127,0);assert(arrange_row==0);turn(0x14,0,0);assert(arrange_row==1);
    turn(0x14,0,1);assert(arrange_rows==10);turn(0x14,127,1);assert(arrange_rows==1);
    turn(K1,0,1);assert(arrange_rows==10);turn(K1,113,1);assert(arrange_rows==2);turn(K1,127,1);assert(arrange_rows==1);shot();
    turn(0x12,0,1);assert(arrange_span==960);turn(0x12,127,1);assert(arrange_span==a.length);
    phase="Grid changes visible subdivisions, cursor step and K2 value";
    int64_t saved_span=arrange_span,saved_left=arrange_left,saved_cursor=arrange_cursor;
    arrange_span=3840;arrange_left=0;grid_probe=1;
    for(unsigned gi=0;gi<5;++gi){
        turn(0x11,gi*26,0);assert(arrange_grid==arrange_grids[gi]);
        memset(grid_positions,0,sizeof grid_positions);grid_lines_seen=0;
        arrange_grid_lines((void*)0x10,62,20);
        int64_t limit=arrange_span<arrange_grid?arrange_span:arrange_grid;
        int expected=(int)(arrange_span/limit);assert(grid_lines_seen==expected);
        for(int64_t t=0;t<arrange_span;t+=limit)assert(grid_positions[arrange_x(t)]);
        arrange_cursor=0;int64_t cursor_before=arrange_cursor;turn(DATA_ENCODER,1,0);assert(arrange_cursor-cursor_before==arrange_grid);
    }
    arrange_grid=240;grid_probe=0;grid_value_seen=0;shot();assert(grid_value_seen);
    arrange_span=30720*16;grid_probe=1;grid_lines_seen=0;arrange_grid_lines((void*)0x10,62,20);assert(grid_lines_seen<=9);grid_probe=0;
    arrange_span=saved_span;arrange_left=saved_left;arrange_cursor=saved_cursor;
    puts("PASS Arrange Grid: K2 updates aligned 1/4, 1/2, 1, 2, 4-beat lines, DATA step and rendered value; zoom-out density bounded");
    turn(0x11,127,0);assert(arrange_grid==arrange_grids[4]);turn(0x11,64,0);
    turn(0x12,0,0);assert(!arrange_left);shot();
    FILE*timeline_trace=draw_trace;char menu_path[4096];snprintf(menu_path,sizeof menu_path,"%s-menus.txt",argv[2]);draw_trace=fopen(menu_path,"w");assert(draw_trace);
    arrange_groups_open=15;press(B3,0);turn(0x14,127,0);assert(arrange_pick==0);drawn_menu_rows=0;shot();assert(drawn_menu_rows==6&&thumb_y==62&&thumb_h>0&&thumb_h<132);
    int previous_pick=0;for(unsigned value=127;value>0;--value){turn(0x14,value,0);assert(arrange_pick>=previous_pick);previous_pick=arrange_pick;}
    turn(0x14,0,0);assert(arrange_pick==arrange_action_count()-1);drawn_menu_rows=0;shot();assert(drawn_menu_rows==6&&thumb_y+thumb_h==194);
    turn(K1,0,0);assert(arrange_pick==0);turn(K1,127,0);assert(arrange_pick==arrange_action_count()-1);
    press(B1,0);action(1);assert(arrange_menu==11);shot();press(B1,0);
    fclose(draw_trace);draw_trace=timeline_trace;
    phase="Range selected by Shift B2 survives DATA confirmation and repeated clicks";
    struct pt_arr_clip range_a,range_b;assert(pt_arr_clip_at(0,&range_a)&&pt_arr_clip_at(1,&range_b));
    int64_t keep_cursor=arrange_cursor;int keep_row=arrange_row;
    arrange_cursor=0;arrange_row=0;arrange_selected=0;arrange_multi_count=0;arrange_range=0;
    press(B2,1);assert(arrange_range&&arrange_anchor==0&&arrange_anchor_row==0);
    arrange_cursor=range_a.start+range_a.length>range_b.start+range_b.length?range_a.start+range_a.length:range_b.start+range_b.length;
    arrange_row=1;press(0x6f,0);assert(!arrange_range&&arrange_multi_count==2&&arrange_is_multi(range_a.id)&&arrange_is_multi(range_b.id));
    press(0x6f,0);assert(!arrange_multi_count&&!arrange_selected);
    assert(!arrange_multi_count);arrange_cursor=keep_cursor;arrange_row=keep_row;
    puts("PASS Arrange selection: Shift B2 rectangle confirms all overlapping blocks on DATA; next DATA on empty space clears group");
    arrange_selected=range_a.id;action(21);assert(arrange_menu==8);swatch_probe=1;swatches_drawn=0;shot();swatch_probe=0;assert(swatches_drawn==6);press(B1,0);arrange_selected=0;
    puts("PASS screen navigation: fader up selects top, down selects bottom; zoom up increases row size; full menu viewport and scrollbar ends, knobs retain direction");
    phase="Play/Record held locally; Stop stays native; Shift B1 toggles Arrange";
    press(0x52,0);press(0x50,0);assert(!song_ui_owns(PHONE_BUTTON,0x51,0,1));
    assert(ops==original_ops&&step_count==original_steps&&!memcmp(source,steps,sizeof steps));
    uint64_t old_ticket=song_ui_ticket();unsigned requests=mixer_requests;press(B1,0);assert(atomic_load(&arrangement_active)&&mixer_requests==requests&&arrange_track_focus&&song_ui_ticket()==old_ticket);
    transport_state=3;press(B1,1);assert(atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active));transport_state=2;
    arrange_close();arrange_open();
    unsigned char stale[16]={0};stale[8]=K1;stale[9]=127;
    assert(song_ui_control_ticket(stale,0,old_ticket)&&ops==original_ops);
    stale[8]=B1;stale[9]=1;assert(song_ui_button_ticket(stale,0,old_ticket)&&!atomic_load(&export_menu_active));
    phase="New/Load invalidates editor, including held Chop up";
    /* Native reset must close the host before any new-project input. */
    action(13);assert(atomic_load(&arrangement_editor));
    assert(song_ui_owns(PHONE_BUTTON,0x4b,0,1));old_ticket=song_ui_ticket();pt_reset();arrange_tick();assert(!atomic_load(&arrangement_active));
    assert(song_ui_owns(PHONE_BUTTON,0x4b,0,0));unsigned char up[16]={0};up[8]=0x4b;assert(song_ui_button_ticket(up,0,old_ticket));assert(!song_ui_owns(PHONE_BUTTON,0x4b,0,0));
    assert(pt_arr_info(&a)&&!a.tracks&&!a.clips&&!pt_count()&&!bridge_active&&!atomic_load(&arrangement_editor));
    FILE*legacy_trace=draw_trace;char workflow_path[4096];snprintf(workflow_path,sizeof workflow_path,"%s-new.txt",argv[2]);draw_trace=fopen(workflow_path,"w");assert(draw_trace);
    paint(screen_obj,(void*)0x10);assert(atomic_load(&arrangement_active));shot();
    press(B3,1);assert(atomic_load(&arrangement_editor)&&bridge_active&&pt_count()==1);
    assert(pt_arr_info(&a)&&a.tracks==1&&a.clips==1);struct pt_arr_clip fresh;assert(pt_arr_clip_at(0,&fresh)&&fresh.start==0&&fresh.length==3840);
    assert(!pt_pattern_assigned(0));press(B1,0);assert(!arrange_selected);shot();
    press(0x6f,0);assert(arrange_selected==fresh.id&&!atomic_load(&arrangement_editor));
    press(0x6f,0);assert(atomic_load(&arrangement_editor));press(B1,0);
    arrange_selected=0;press(0x6f,0);assert(arrange_selected==fresh.id);arrange_begin_edit();assert(arrange_editing);uint64_t unchanged_revision=a.revision;
    turn(DATA_ENCODER,2,0);assert(arrange_draft.start==1920);shot();assert(pt_arr_info(&a)&&a.revision==unchanged_revision&&pt_arr_clip_at(0,&fresh)&&fresh.start==0);
    press(B1,0);assert(!arrange_editing&&arrange_selected==fresh.id);arrange_begin_edit();turn(DATA_ENCODER,2,0);turn(0x12,0,0);press(B3,0);
    assert(!arrange_editing&&pt_arr_clip_at(0,&fresh)&&fresh.start==1920&&fresh.length==960);shot();
    press(MINUS,1);assert(pt_arr_clip_at(0,&fresh)&&fresh.start==0&&fresh.length==3840);press(PLUS,1);
    press(0x6f,1);turn(DATA_ENCODER,6,0);press(B2,1);turn(DATA_ENCODER,1,0);assert(arrange_range);shot();
    press(B3,1);assert(atomic_load(&arrangement_editor)&&pt_count()==2);press(B1,0);
    assert(pt_arr_clip_at(1,&fresh)&&fresh.start==7680&&fresh.length==1920);shot();
    action(2);turn(DATA_ENCODER,4,0);action(3);assert(pt_arr_info(&a)&&a.clips==3);struct pt_arr_clip copied;assert(arrange_clip(arrange_selected,&copied)&&copied.pattern!=fresh.pattern);
    uint64_t copied_pattern=copied.pattern;action(15);assert(pt_count()==4&&arrange_clip(copied.id,&copied)&&copied.pattern!=copied_pattern);press(MINUS,1);assert(pt_count()==3&&arrange_clip(copied.id,&copied)&&copied.pattern==copied_pattern);
    assert(ops==original_ops&&step_count==original_steps&&!memcmp(source,steps,sizeof steps));
    FILE*direct_trace=draw_trace;char separate_path[4096];snprintf(separate_path,sizeof separate_path,"%s-separate.txt",argv[2]);draw_trace=fopen(separate_path,"w");assert(draw_trace);
    arrange_track_focus=0;arrange_selected=0;arrange_range=0;arrange_multi_count=0;arrange_cursor=7680;shot();action(13);assert(atomic_load(&arrangement_editor)&&bridge_clip==fresh.id&&bridge_separated);
    int part_index=pt_pattern_index(fresh.pattern);struct pt_entry part_entry;assert(part_index>=0&&pt_info((unsigned)part_index,&part_entry));
    struct step_event two[2]={notes[0].event,notes[0].event};two[0].time=0;two[0].data[32]=0;two[1].time=960;two[1].data[32]=1;
    struct pr_plan addition={0};addition.revision=part_entry.revision;addition.added=two;addition.added_count=2;assert(pt_commit((unsigned)part_index,&addition));
    struct pr_note selection[2];assert(pt_notes((unsigned)part_index,selection,2,NULL)==2);selection[0].selected=1;uint64_t child=0;
    assert(pt_arr_separate(fresh.id,fresh.pattern,pt_serial(),selection,2,0,&child));bridge_active=0;bridge_separated(child);
    struct pt_arr_clip part;struct pt_arr_track part_row;assert(!atomic_load(&arrangement_editor)&&arrange_selected==child&&pt_arr_clip_by_id(child,&part)&&pt_arr_track_at((unsigned)arrange_row,&part_row)&&part_row.id==part.track&&arrange_cursor==part.start);shot();
    fclose(draw_trace);draw_trace=direct_trace;
    arrange_track_focus=0;arrange_cursor=15360;assert(song_ui_owns(PHONE_BUTTON,0x6f,0,1));unsigned char held[16]={0};held[8]=0x6f;held[9]=1;assert(song_ui_button(held,0));turn(DATA_ENCODER,1,0);assert(arrange_range&&arrange_data_held);
    old_ticket=song_ui_ticket();pt_reset();arrange_tick();held[9]=0;assert(song_ui_button_ticket(held,0,old_ticket)&&!arrange_data_held&&!arrange_selected);
    fclose(draw_trace);draw_trace=legacy_trace;
    fclose(draw_trace);draw_trace=NULL;
    phase="User Seq128 remains ordinary data on Arrange entry, rejected fallback and return";
    FN(0x236f0d0,void(*)(void*))((char*)sequencer_obj+0x178);
    void*user128=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(user128!=MAP_FAILED);
    memset(user128,0xa5,4096);FIELD(user128,0x480,int)=127;unsigned char user128_before[4096];memcpy(user128_before,user128,4096);
    assert(!mprotect(user128,4096,PROT_READ));
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,user128);
    int lifecycle_ops=ops;unsigned old_renders=export_render_calls;
    unsigned char lifecycle_song[sizeof steps];memcpy(lifecycle_song,steps,sizeof steps);
    for(unsigned running=0;running<2;++running){
     transport_state=2|running;arrange_open();song_ui_prepare_editor();arrange_sequence_restore_tick();arrange_slot_guard_tick();
     if(!running){own_test=0;arrange_play_start(0);assert(!arrange_own&&!arrange_play_state&&export_render_calls==old_renders);}
     arrange_close();song_ui_prepare_editor();
     assert(FN(0x2909ce0,int(*)(void*))(sequencer_obj)==127&&FIELD(sequencer_obj,0x1c8,void*)==user128);
     assert(ops==lifecycle_ops&&!memcmp(lifecycle_song,steps,sizeof steps)&&!memcmp(user128_before,user128,4096));
    }
    transport_state=2;unsigned protected_ons=own_calls,protected_stops=own_stops;own_test=1;arrange_play_start(0);assert(arrange_own);own_status=2;arrange_play_tick();arrange_transport_stop(0);own_status=0;arrange_play_tick();own_test=0;own_calls=protected_ons;own_stops=protected_stops;
    export_render_result=1;arrange_export_name_save("Protected128");arrange_export_continue();assert(arrange_export_pending==2);private_export_state=3;arrange_export_continue();assert(!arrange_export_pending);export_render_result=-1;
    assert(ops==lifecycle_ops&&!memcmp(lifecycle_song,steps,sizeof steps)&&!memcmp(user128_before,user128,4096)&&FIELD(sequencer_obj,0x1c8,void*)==user128);
    transport_state=2;FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,sequences[3]);assert(!munmap(user128,4096));
    arrange_open();arrange_cursor=5760;atomic_store(&shown,0);atomic_store(&arrange_return_available,1);
    assert(song_ui_request_arrange_return());song_ui_tick();assert(returned_to_song==1);
    arrange_play_state=0;arrange_epoch=pt_epoch();atomic_store(&arrangement_active,1);
    forget(screen_obj);assert(!screen&&atomic_load(&arrangement_active)&&arrange_detached);
    pt_reset();song_ui_tick();assert(!atomic_load(&arrangement_active)&&!atomic_load(&arrange_return_available));
    puts("PASS no service128: read-only user Seq128 preserved on stopped/running entry/return and failed Play; no fallback renderer or native Song edits; retained session/project reset");
    puts("PASS Arrange direct workflow: B3 New/Open/Edit/Apply, DATA selection, B2 range length, preview/cancel without Store writes, one-step Undo, atomic variation of one reference, unassigned fresh project, stale held DATA release and original native Song untouched");
    check_track_focus();
    check_pitch_preview();
    check_track_instrument();
    /* Device snapshot: stray lane Pad16 copied an empty Seq16 onto a new row. */
    pt_reset();pt_expect_epoch(0);uint64_t regression_block;assert(pt_arr_new_pattern(0,0,0,3840,&regression_block));
    screen=screen_obj;atomic_store(&shown,1);atomic_store(&arrangement_active,1);atomic_store(&arrangement_editor,0);arrange_epoch=pt_epoch();arrange_row=0;arrange_cursor=0;arrange_menu=0;empty_sequence_fixture=1;
    struct pt_arrangement before_empty,after_empty;assert(pt_arr_info(&before_empty));uint64_t empty_receipt=pt_serial();
    song_ui_pattern_pad_velocity(15,0,100,song_ui_ticket());assert(pt_arr_info(&after_empty)&&pt_serial()==empty_receipt&&after_empty.tracks==before_empty.tracks&&after_empty.clips==before_empty.clips);
    arrange_add_seq_slot(15);assert(pt_serial()==empty_receipt);arrange_add_seq_slot(127);assert(pt_serial()==empty_receipt);empty_sequence_fixture=0;
    puts("PASS empty sequence insertion: lane Pad16 and Add Seq reject empty native sequences without copied patterns, extra tracks or Undo writes; service Seq128 remains protected");
    colour_sequence_fixture=1;uint64_t colour_receipt=pt_serial();uint32_t sequence_rgb=music_identity_rgb((unsigned)music_sequence_colour(3));
    arrange_add_seq_slot(3);assert(pt_serial()==colour_receipt+1);struct pt_arr_clip colour_first;assert(pt_arr_clip_by_id(arrange_selected,&colour_first)&&arrange_block_rgb(colour_first.pattern)==sequence_rgb);
    arrange_add_seq_slot(3);struct pt_arr_clip colour_second;assert(pt_arr_clip_by_id(arrange_selected,&colour_second)&&colour_first.pattern!=colour_second.pattern&&arrange_block_rgb(colour_second.pattern)==sequence_rgb&&pt_serial()==colour_receipt+2);
    assert(pt_history(-1)&&pt_history(-1));colour_sequence_fixture=0;
    puts("PASS actual Add Seq UI: source colour captured on both repeated independent insertions, fallback new row retains RGB, one Undo each");
    arrange_play_state=arrange_range=arrange_multi_count=arrange_track_focus=0;arrange_loop=1;arrange_selected=regression_block;arrange_left=0;arrange_span=7680;
    int64_t loop_from,loop_to;assert(arrange_visible_loop(&loop_from,&loop_to)&&loop_from==0&&loop_to==3840);
    loop_probe=1;loop_fills=0;memset(loop_boundaries,0,sizeof loop_boundaries);
    char loop_path[4096];snprintf(loop_path,sizeof loop_path,"%s-loop.txt",argv[2]);draw_trace=fopen(loop_path,"w");assert(draw_trace);shot();fclose(draw_trace);draw_trace=NULL;
    assert(loop_fills>=2&&loop_boundaries[72]&&loop_boundaries[192]);
    arrange_left=1920;memset(loop_boundaries,0,sizeof loop_boundaries);shot();assert(!loop_boundaries[72]&&loop_boundaries[132]);
    arrange_range=1;arrange_anchor=4500;arrange_cursor=5500;arrange_grid=240;assert(arrange_visible_loop(&loop_from,&loop_to)&&loop_from==3840&&loop_to==7680);
    arrange_play_state=2;arrange_play_looping=1;arrange_play_from=480;arrange_play_to=2400;
    assert(arrange_visible_loop(&loop_from,&loop_to)&&loop_from==480&&loop_to==2400); /* exact recorded loop, selection cannot move it */
    arrange_loop=0;assert(arrange_visible_loop(&loop_from,&loop_to)); /* toggle applies on next Play */
    arrange_play_state=arrange_play_looping=0;assert(!arrange_visible_loop(&loop_from,&loop_to));
    loop_fills=0;memset(loop_boundaries,0,sizeof loop_boundaries);shot();assert(!loop_fills);loop_probe=0;
    puts("PASS Loop visuals: shaded window, ruler-spanning boundary lines, offscreen edge clipping, bar-snapped stopped range, frozen exact playback/recording range and Loop Off");
    struct pt_arrangement missing_before;assert(pt_arr_info(&missing_before));
    struct pt_arr_audio_take missing_take={.track=missing_before.tracks,.pad=5,.sources=2,.rate=44100,.frames=44100,.length=3840};
    snprintf(missing_take.asset,sizeof missing_take.asset,"am-mod-missing-ui-%ld.wav",(long)getpid());
    char missing_path[256];snprintf(missing_path,sizeof missing_path,"/tmp/%s",missing_take.asset);unlink(missing_path);
    uint64_t missing_id=0;unsigned missing_tracks[3];assert(pt_arr_add_audio(&missing_take,1,pt_epoch(),missing_before.revision,&missing_id,missing_tracks));
    arrange_missing_at=0;arrange_tick();assert(arrange_audio_missing(missing_id));
    struct pt_arr_clip missing_clip;assert(pt_arr_clip_by_id(missing_id,&missing_clip));arrange_row=arrange_track_index(missing_clip.track);arrange_top=arrange_row;arrange_left=0;arrange_span=7680;arrange_menu=arrange_track_focus=0;
    missing_labels=0;shot();assert(missing_labels);
    FILE*restored=fopen(missing_path,"wb");assert(restored);fputs("present",restored);fclose(restored);arrange_missing_at=0;arrange_tick();assert(!arrange_audio_missing(missing_id));
    unlink(missing_path);arrange_missing_at=0;arrange_tick();assert(arrange_audio_missing(missing_id));
    struct pt_arr_clip retained;assert(pt_arr_clip_by_id(missing_id,&retained)&&retained.start==missing_clip.start&&retained.length==missing_clip.length);
    puts("PASS missing audio UI: visible No audio block, delete/restore refreshed outside per-block painting, timeline and Store preserved");
    #include "check_audio_editor_ui.inc"
    /* Undo can reuse a pattern id/revision for a new empty pattern. */
    pt_reset();pt_expect_epoch(0);uint64_t cache_base,cache_copy,cache_empty;assert(pt_arr_new_pattern(0,0,0,3840,&cache_base));struct pt_arr_clip cache_clip;assert(pt_arr_clip_by_id(cache_base,&cache_clip));
    int cache_index=pt_pattern_index(cache_clip.pattern);struct pt_entry cache_entry;assert(cache_index>=0&&pt_info((unsigned)cache_index,&cache_entry));
    struct step_event cache_note={.type=3};float cache_velocity=.5f;int64_t cache_gate=960;memcpy(cache_note.data,&cache_velocity,4);memcpy(cache_note.data+24,&cache_gate,8);cache_note.data[34]=100;
    struct pr_plan cache_plan={.revision=cache_entry.revision,.added=&cache_note,.added_count=1};assert(pt_commit((unsigned)cache_index,&cache_plan));
    assert(pt_arr_copy_independent(cache_base,cache_clip.track,3840,&cache_copy)&&pt_arr_clip_by_id(cache_copy,&cache_clip));uint64_t cached_pattern=cache_clip.pattern;const struct arrange_notes*cached=arrange_notes_for(cached_pattern);assert(cached&&cached->count==1);
    assert(pt_history(-1)&&pt_arr_new_pattern(0,0,0,3840,&cache_empty)&&pt_arr_clip_by_id(cache_empty,&cache_clip)&&cache_clip.pattern==cached_pattern);cached=arrange_notes_for(cached_pattern);assert(cached&&!cached->count);
    puts("PASS empty thumbnail after Undo/id reuse: cached notes do not leak into a new empty pattern");
    #include "check_arrange_library.inc"
    #include "check_block_titles.inc"
    #include "check_block_instrument_ui.inc"
    #include "check_arrange_zoom.inc"
    #include "check_arrange_selection.inc"
    /* The real Play handler takes the independent branch with no native Song.
     * UI fixture owns only the asynchronous C facade; DSP is verified separately. */
    pt_reset();pt_expect_epoch(0);assert(pt_arr_new_pattern(0,0,0,7680,&cache_base));
    screen=screen_obj;arrange_epoch=pt_epoch();atomic_store(&arrangement_active,1);atomic_store(&arrangement_editor,0);
    arrange_menu=arrange_editing=arrange_track_focus=arrange_range=arrange_play_state=arrange_own=0;arrange_selected=0;transport_state=2;
    own_test=1;own_calls=own_stops=0;void*own_song=FIELD(sequencer_obj,0x1270,void*);FIELD(sequencer_obj,0x1270,void*)=NULL;unsigned own_songs=FIELD(sequencer_obj,0x126c,unsigned);FIELD(sequencer_obj,0x126c,unsigned)=0;
    int saved_song_count=step_count;int own_ops=ops;uint64_t own_receipt=pt_serial();
    arrange_cursor=1920;arrange_loop=0;assert(arrange_button(0x52,1));
    assert(own_calls==1&&arrange_own&&arrange_play_state==1&&own_left==0&&own_right==0&&own_at==1920);
    own_status=2;arrange_play_tick();assert(arrange_play_state==2);
    struct am_arrange_transport_view own_view;assert(song_ui_arrange_transport_read(&own_view)&&own_view.backend==2&&own_view.position==1920);
    assert(arrange_button(0x51,0)&&own_stops==1&&arrange_play_state==3);
    arrange_play_tick();assert(arrange_own);own_status=0;arrange_play_tick();assert(!arrange_own&&!arrange_play_state);
    arrange_loop=1;arrange_range=1;arrange_anchor=3840;arrange_cursor=5760;arrange_grid=240;
    assert(arrange_button(0x52,1));assert(own_calls==2&&own_left==3840&&own_right==7680&&own_at==5760);
    own_status=2;own_tick=4000;arrange_play_tick();assert(song_ui_arrange_transport_read(&own_view)&&own_view.position==4000);
    assert(arrange_button(0x52,0)&&arrange_restart_at&&arrange_restart_own&&own_stops==2);
    own_status=0;arrange_play_tick();arrange_restart_at=arrange_restart_own=0;
    assert(arrange_button(0x52,0));assert(own_calls==3&&own_left==3840&&own_right==7680&&own_at==3840);
    assert(pt_serial()==own_receipt&&step_count==saved_song_count&&ops==own_ops);
    arrange_transport_stop(0);own_status=0;arrange_play_tick();
    own_test=2;assert(arrange_button(0x52,0));assert(arrange_own&&arrange_play_state==4&&atomic_load(&arrange_audio_preparing));
    own_status=1;arrange_play_tick();assert(arrange_play_state==1&&!atomic_load(&arrange_audio_preparing));own_status=2;arrange_play_tick();assert(arrange_play_state==2);
    arrange_transport_stop(0);own_status=0;arrange_play_tick();
    assert(arrange_button(0x52,0)&&arrange_play_state==4);assert(arrange_button(0x51,0));arrange_play_tick();assert(!arrange_own&&!arrange_play_state&&!atomic_load(&arrange_audio_preparing));
    own_test=0;arrange_loop=arrange_range=0;FIELD(sequencer_obj,0x1270,void*)=own_song;FIELD(sequencer_obj,0x126c,unsigned)=own_songs;
    puts("PASS independent Play UI: native Song unavailable, no Seq128 materialization or Song swap, Continue cursor, complete Loop after Continue, async Stop acknowledgement and repeat Play routing; backend2 position maps once");
    pt_reset();pt_expect_epoch(0);assert(pt_arr_new_pattern(0,0,0,3840,&cache_base));
    screen=screen_obj;arrange_epoch=pt_epoch();atomic_store(&arrangement_active,1);arrange_menu=arrange_track_focus=arrange_play_state=arrange_own=0;transport_state=2;
    struct pt_arrangement length_before,length_after;assert(pt_arr_info(&length_before));uint64_t length_receipt=pt_serial();
    action(11);assert(arrange_menu==17&&arrange_length_draft==length_before.length);
    turn(DATA_ENCODER,1,0);assert(arrange_menu==17&&arrange_length_draft==length_before.length+3840&&pt_serial()==length_receipt);
    turn(DATA_ENCODER,1,1);assert(arrange_length_draft==length_before.length+19200);press(B3,0);
    assert(arrange_menu==17&&pt_arr_info(&length_after)&&length_after.length==length_before.length+19200);
    length_receipt=pt_serial();press(B3,0);assert(pt_serial()==length_receipt&&arrange_menu==17);
    turn(DATA_ENCODER,127,0);press(B1,0);assert(arrange_menu==1&&pt_serial()==length_receipt);
    assert(pt_history(-1)&&pt_arr_info(&length_after)&&length_after.length==length_before.length);press(B1,0);
    action(11);turn(K1,0,0);assert(arrange_length_draft==3840);press(B3,0);assert(arrange_menu==17&&pt_arr_info(&length_after)&&length_after.length==3840);
    uint64_t stale_length=pt_serial();turn(DATA_ENCODER,1,0);assert(pt_arr_add_track("changed",&cache_copy));press(B3,0);assert(arrange_menu==17&&pt_serial()!=stale_length&&pt_arr_info(&length_after)&&length_after.length==3840);press(B1,0);
    puts("PASS Song length UI: persistent editor, DATA one bar / Shift four, no Store writes while adjusting/cancelling, Apply stays open, unchanged Apply has no Undo, one Undo restores length, minimum keeps blocks, stale draft refused");
    phase="Pads row mix export provenance";pt_reset();pt_expect_epoch(0);
    struct step_event mix_note={0};mix_note.type=3;mix_note.data[32]=60;mix_note.data[34]=100;float velocity=.75f;int64_t gate=120;memcpy(mix_note.data,&velocity,4);memcpy(mix_note.data+24,&gate,8);
    int mix_map[128];for(unsigned n=0;n<128;++n)mix_map[n]=(int)n;struct pt_arrangement mix_song;uint64_t mix_id[2];
    assert(pt_arr_info(&mix_song)&&pt_arr_record_pads(0,0,960,&mix_note,1,"program",mix_map,pt_epoch(),mix_song.revision,mix_id));
    uint64_t mix_second_row;assert(pt_arr_add_track("Pads 2",&mix_second_row));
    assert(pt_arr_info(&mix_song)&&pt_arr_record_pads(mix_second_row,480,960,&mix_note,1,"program",mix_map,pt_epoch(),mix_song.revision,mix_id+1));
    struct pt_arr_clip mix_clip;assert(pt_arr_clip_by_id(mix_id[0],&mix_clip)&&pt_arr_track_mix(mix_clip.track,0,-60,25));assert(pt_arr_clip_by_id(mix_id[1],&mix_clip)&&pt_arr_track_mix(mix_clip.track,0,0,-50));
    struct step_event mix_events[8];float mix_gain[8][2];unsigned mix_count=0;int64_t mix_ticks=0;uint64_t mix_receipt=pt_serial();
    assert(am_arrange_render_window_mixed("program",mix_map,0,0,NULL,0,mix_receipt,mix_events,8,&mix_count,&mix_ticks,mix_gain)&&mix_count==2&&pt_serial()==mix_receipt);
    assert(fabsf(mix_gain[0][0]-powf(10,-.3f)*.5f)<1e-6f&&fabsf(mix_gain[0][1]-powf(10,-.3f))<1e-6f&&mix_gain[1][0]==1&&mix_gain[1][1]==0);
    for(unsigned n=0;n<2;++n){float v=0;memcpy(&v,mix_events[n].data,4);assert(v==velocity);}
    puts("PASS Pads row Level/Pan export: note provenance selects separate row gains at shared pad, sorted immutable snapshot, no velocity or Store changes");
    phase="Overlap layers, picker and sample destinations";pt_reset();pt_expect_epoch(0);
    uint64_t overlap_track;assert(pt_arr_add_track("Overlap",&overlap_track));struct pt_arrangement overlap_a;assert(pt_arr_info(&overlap_a));
    struct pt_arr_audio_take overlap_take={.track=0,.pad=5,.sources=1,.rate=44100,.frames=44100,.length=1920,.bpm=120};snprintf(overlap_take.asset,sizeof overlap_take.asset,"first-ui.wav");uint64_t overlap_ids[2];
    assert(pt_arr_import_audio(&overlap_take,pt_epoch(),overlap_a.revision,&overlap_ids[0]));overlap_take.start=960;snprintf(overlap_take.asset,sizeof overlap_take.asset,"second-ui.wav");assert(pt_arr_info(&overlap_a)&&pt_arr_import_audio(&overlap_take,pt_epoch(),overlap_a.revision,&overlap_ids[1]));
    screen=screen_obj;arrange_epoch=pt_epoch();atomic_store(&shown,1);atomic_store(&arrangement_active,1);arrange_menu=arrange_selected=arrange_multi_count=arrange_track_focus=arrange_play_state=arrange_own=0;transport_state=2;arrange_row=arrange_top=0;arrange_rows=4;arrange_cursor=960;arrange_left=0;arrange_span=7680;
    uint64_t overlap_serial=pt_serial();arrange_stack_prepare(overlap_track,50,NULL,arrange_selected);assert(arrange_stack_lanes==2&&arrange_stack_slot(overlap_ids[0])!=arrange_stack_slot(overlap_ids[1]));
    press(0x6f,0);assert(arrange_menu==21&&arrange_overlap_count==2&&pt_serial()==overlap_serial);turn(DATA_ENCODER,1,0);assert(arrange_overlap_pick==1);shot();press(B3,0);assert(!arrange_menu&&arrange_selected==overlap_ids[1]);
    press(0x6f,0);assert(arrange_menu==21);press(B3,1);assert(!arrange_menu&&arrange_multi_count==1&&arrange_is_multi(overlap_ids[1]));
    press(0x6f,0);assert(arrange_menu==21&&arrange_multi_count==1);turn(DATA_ENCODER,127,0);press(B3,1);assert(arrange_multi_count==2&&arrange_is_multi(overlap_ids[0])&&arrange_is_multi(overlap_ids[1]));
    arrange_multi_count=0;arrange_selected=overlap_ids[1];press(0x6f,0);assert(arrange_menu==21);press(B1,0);assert(!arrange_menu&&arrange_selected==overlap_ids[1]);
    action(29);assert(arrange_menu==7&&arrange_name_kind==5);turn(0x12,0,0);assert(!arrange_export_external);turn(0x12,127,0);assert(arrange_export_external);press(B1,0);assert(!arrange_menu&&pt_serial()==overlap_serial);
    action(30);assert(arrange_menu==20&&arrange_render_mode==2);turn(K1,127,0);turn(0x11,127,0);assert(arrange_render_pad==127);turn(DATA_ENCODER,127,0);assert(arrange_render_pad==126);shot();press(B1,0);assert(!arrange_menu&&pt_serial()==overlap_serial);
    puts("PASS overlap/sample UI: separate visual layers, picker selects each overlapping block, Shift+B3 additive selection, Cancel restores selection; save sample Internal/SD naming and empty-pad bank/pad/DATA destinations; no Store changes on Cancel");
    check_automation_editor();check_flex_editor();check_curve_tools();check_lfo_editor_controls();check_inline_block_editing();check_inline_audio_placement();check_row_and_point_gestures();
    puts("PASS Arrange UI: real SongScreen overlay, Sequential/Export regression, paired ownership, blocked running entry/play/record, cursor/fader/zoom/scroll, insert/reference copy/rejected overlap, Chop/join/shared history, mute/solo, confirmed deletion, project reset and held releases; native song unchanged. Fixtures; no application build or hardware.");
    return 0;
}
