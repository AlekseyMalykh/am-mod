#define AM_ARRANGE_AUDIO_DIRECTORY "/tmp"
/* Real SongScreen hook + production Arrange overlay, native graphics/model
 * fixtures. Runs the entire existing Sequential/Export regression first. */
#define MPC_PATTERN_TOOLS_TRIAL 1
#define SONG_UI_PROOF_MAIN sequential_main
#include "check_song_ui.c"
#undef SONG_UI_PROOF_MAIN
static char pattern_library_root[1024];
int am_midi_file_root(char*out,size_t size){return pattern_library_root[0]&&snprintf(out,size,"%s",pattern_library_root)>0&&strlen(pattern_library_root)<size;}
static unsigned mixer_requests;
void phone_native_open_mixer(void){++mixer_requests;}
static int empty_sequence_fixture;
int step_native_read_seq(void*sequencer,int slot,struct step_event*out,unsigned cap,unsigned*count,int64_t*length,const char**key,int map[128]){
 (void)sequencer;(void)out;(void)cap;if(!empty_sequence_fixture)return -1;
 *count=0;*length=7680;*key="program";for(unsigned i=0;i<128;++i)map[i]=(int)i;return slot;
}
static unsigned own_test,own_status,own_calls,own_stops;
static int64_t own_left,own_right,own_at,own_tick;
int step_native_arrange_synth_prepare(void){return 1;}
int am_arrange_playback_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm){
 (void)loop;assert(bpm>=20);if(!own_test)return 0;
 ++own_calls;own_left=from;own_right=to;own_at=at;own_tick=at;own_status=own_test==2?4:1;return 1;
}
void am_arrange_playback_stop(void){++own_stops;own_status=own_status==4?0:3;}
unsigned am_arrange_playback_state(void){return own_status;}
int64_t am_arrange_playback_clock(uint64_t*serial,unsigned*running){if(serial)*serial=7;if(running)*running=own_status==2;return own_tick;}
void am_arrange_playback_collect(void){}
static unsigned transport_state=2;
unsigned step_native_transport_state(void){return transport_state;}
static int transport_sequence=127;
void step_native_transport_view(struct step_transport_view*out){*out=(struct step_transport_view){transport_state,1,transport_sequence,0,0,960};}
static int64_t transport_ticks;
int64_t step_native_arrange_clock_ticks(uint64_t*serial,unsigned*running){if(serial)*serial=1;if(running)*running=(transport_state&3u)==3u;return transport_ticks;}
/* Song handoff fixture. The real reused editor is tested with poisoned
 * Events pointers in check_pattern_ui_native.c, not duplicated here. */
static void transition_insert(void**ctx,void*song,long step,int seq,int rep){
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
static unsigned title_probe,title_count;
static unsigned track_mute_red,track_solo_green;
static char b_labels[3][40];
static unsigned loop_probe,loop_fills;static unsigned char loop_boundaries[320];
static void ink(void*g,uint32_t c){(void)g;trace_ink=c;}
static void box(void*g,int x,int y,int w,int h){(void)g;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);if(loop_probe){if(trace_ink==0xff70c8dfu&&w==2&&y==47&&h==150)loop_boundaries[x]=1;if(trace_ink==0xff172c36u||trace_ink==0xff293c46u)++loop_fills;}if(swatch_probe&&w==12&&h==12&&x==12)++swatches_drawn;if(preview_note_probe){assert(preview_note_count<16);preview_note_y[preview_note_count]=y;preview_note_w[preview_note_count++]=w;}if(grid_probe&&w==1&&x>=72&&x<312){grid_positions[x]=1;++grid_lines_seen;}if(x==314&&trace_ink==0xffffc247u){thumb_y=y;thumb_h=h;}if(draw_trace)fprintf(draw_trace,"R %d %d %d %d %08x\n",x,y,w,h,trace_ink);}
static void font_make(uint64_t*f,int face,float size){(void)face;*f=0;trace_size=size;}
static void label(void*g,const uint64_t*s,int x,int y,int w,int h,int flags,int lines,float scale){
    (void)g;(void)s;(void)lines;(void)scale;if(!strcmp(drawn,"No audio"))++missing_labels;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);
    if(x<30&&y>=62&&y<196&&!strcmp(drawn,"M")&&trace_ink==0xffff4747u)++track_mute_red;
    if(x<30&&y>=62&&y<196&&!strcmp(drawn,"S")&&trace_ink==0xff40d070u)++track_solo_green;
    if(title_probe&&(!strcmp(drawn,"Guitar phrase")||!strcmp(drawn,"Audio"))){assert(flags==0x24&&h==11&&x>=74);++title_count;}
    if(y==4&&h==25&&(x==0||x==107||x==214))snprintf(b_labels[x==0?0:x==107?1:2],40,"%.39s",drawn);
    if((x==11||x==25)&&y>=62&&y<194&&h==22)++drawn_menu_rows;
    if(x==110&&y==226&&!strcmp(drawn,"0.25 beat"))grid_value_seen=1;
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
    unsigned group=0;while(group<3&&order>=(unsigned)arrange_group_from[group+1])++group;
    int rows[ARRANGE_ORDER_COUNT+4],n=arrange_action_rows(rows),pick=-1;
    if(!(arrange_groups_open&(1u<<group))){for(int i=0;i<n;++i)if(rows[i]==-1-(int)group)pick=i;
        assert(pick>=0);turn(DATA_ENCODER,(unsigned)pick,0);press(B3,0);assert(arrange_menu==1);}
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
#include "check_arrange_pitch_preview.inc"
#include "check_arrange_track_focus.inc"
int main(int argc,char**argv){
    assert(argc==3);assert(!sequential_main(2,argv));
    screen=screen_obj;atomic_store(&shown,1);pt_init(elf_image);
    int mapping[128],outputs[128];for(int i=0;i<128;++i){mapping[i]=i;outputs[i]=0;}
    struct pr_note notes[2]={0};
    for(unsigned i=0;i<2;++i){notes[i].sound=36;notes[i].event.type=3;notes[i].event.time=i*3840;float v=.8f;memcpy(notes[i].event.data,&v,4);int64_t gate=10000;memcpy(notes[i].event.data+24,&gate,8);notes[i].event.data[32]=36;notes[i].event.data[34]=100;}
    assert(pt_capture(notes,2,7680,1,"song-ui-program",mapping,outputs,0)&&pt_count()==1);
    int original_ops=ops,original_steps=step_count;unsigned char source[sizeof steps];memcpy(source,steps,sizeof steps);
    phase="Song opens Arrange directly; running first-entry waits without native list";
    transport_state=3;paint(screen_obj,(void*)0x10);assert(!atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active));
    turn(K1,127,0);turn(DATA_ENCODER,1,0);press(B3,0);assert(ops==original_ops&&step_count==original_steps&&!memcmp(source,steps,sizeof steps));
    transport_state=2;song_ui_tick();paint(screen_obj,(void*)0x10);assert(atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active)&&song_menu_items()==export_items());
    stub(0x102d5e0,ink);stub(0x102e000,box);stub(0x1082810,font_make);stub(0x10817b0,label);
    draw_trace=fopen(argv[2],"w");assert(draw_trace);shot();
    assert(!strcmp(b_labels[0],"Tracks")&&strstr(b_labels[1],"Follow")&&!strcmp(b_labels[2],"Actions"));
    atomic_store(&export_shift,1);shot();assert(!strcmp(b_labels[0],"Export")&&strstr(b_labels[1],"Range")&&!strcmp(b_labels[2],"New block"));atomic_store(&export_shift,0);
    press(B3,0);assert(arrange_menu==1);press(B1,1);assert(!arrange_menu&&atomic_load(&arrangement_active)&&!atomic_load(&export_menu_active));
    puts("PASS Song B buttons: Mixer/Follow/Actions, Shift Export/Range/New block, menu Shift+B1 cancels without exporting");

    action(0);struct pt_arrangement a;assert(pt_arr_info(&a)&&a.tracks==1);
    action(1);assert(arrange_menu==11);press(B2,0);assert(arrange_menu==12);turn(DATA_ENCODER,4,0);press(B3,0);assert(pt_arr_info(&a)&&a.clips==1&&arrange_selected);shot();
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
    press(0x6f,0);turn(DATA_ENCODER,125,0);assert(arrange_cursor==0);press(0x6f,0);action(7);assert(pt_arr_info(&a)&&a.clips==1);shot();
    phase="Copy reference to second track and non-destructive rejected overlap";
    action(2);action(0);assert(arrange_row==1);turn(DATA_ENCODER,8,0);action(3);assert(pt_arr_info(&a)&&a.clips==2&&pt_count()==2);shot();
    uint64_t revision=a.revision;action(3);assert(pt_arr_info(&a)&&a.revision==revision&&a.clips==2);press(B1,0);
    action(8);struct pt_arr_track t;assert(pt_arr_track_at(1,&t)&&t.muted);action(9);assert(pt_arr_track_at(1,&t)&&t.solo);
    phase="Zoom/scroll, boundary Chop refused, delete requires confirmation";
    int64_t before_span=arrange_span;turn(DATA_ENCODER,1,1);assert(arrange_span<before_span);turn(0x14,127,1);assert(arrange_rows==3);
    turn(0x12,127,0);shot();press(0x4b,0);assert(pt_arr_info(&a)&&a.clips==2);
    action(10);assert(arrange_menu==3);press(B1,0);assert(pt_arr_info(&a)&&a.clips==2);
    action(10);press(B3,0);assert(pt_arr_info(&a)&&a.clips==1);press(MINUS,1);assert(pt_arr_info(&a)&&a.clips==2);
    phase="Fader follows screen direction; six filled menu rows and visible scrollbar endpoints";
    turn(0x14,127,0);assert(arrange_row==0);turn(0x14,0,0);assert(arrange_row==1);
    turn(0x14,0,1);assert(arrange_rows==6);turn(0x14,127,1);assert(arrange_rows==3);
    turn(K1,0,1);assert(arrange_rows==6);turn(K1,127,1);assert(arrange_rows==3);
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
    phase="Retained Arrange returns while playing; native sequence selection restored after Stop";
    /* Real pinned Property<Sequence*> constructor/setter/getter; native Song
     * commands remain fixture boundaries as in the rest of this test. */
    FN(0x236f0d0,void(*)(void*))((char*)sequencer_obj+0x178);
    for(int i=0;i<16;++i)FIELD(sequences[i],0x480,int)=i;
    static unsigned char service_sequence[0x490];FIELD(service_sequence,0x480,int)=ARRANGE_SLOT;
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,sequences[3]);
    assert(FN(0x2909ce0,int(*)(void*))(sequencer_obj)==3);
    atomic_store(&arrangement_active,1);arrange_epoch=pt_epoch();arrange_cursor=5760;
    transport_state=3;arrange_open();assert(arrange_cursor==5760&&atomic_load(&arrangement_active));
    atomic_store(&shown,0);atomic_store(&arrange_return_available,1);
    assert(song_ui_request_arrange_return()&&atomic_load(&arrange_return_requested));
    song_ui_tick();assert(returned_to_song==1);
    stub(0x19a2d20,transition_insert);
    struct song_ref saved_ref;screen=screen_obj;assert(song_ref_any(&saved_ref));
    arrange_play_commit(&saved_ref,"fixture");atomic_store(&shown,0);
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,service_sequence);
    assert(atomic_load(&arrange_service_busy));
    /* Native Song playback remains [128 x1], independently of the real
     * editor property. No transport command is issued on exit or return. */
    arrange_play_state=2;int play_ops=ops;
    /* A queued service selection is not evidence that the audio player has
     * switched yet. Restoring here raced native preparation in the full VM. */
    transport_sequence=3;song_ui_prepare_editor();assert(FIELD(sequencer_obj,0x1c8,void*)==service_sequence&&ops==play_ops);
    /* Sample handoff can temporarily remove NowPosition's source model.
     * Before actual playback this must wait; afterwards restore the editor. */
    transport_sequence=-1;arrange_was_running=0;song_ui_prepare_editor();
    assert(FIELD(sequencer_obj,0x1c8,void*)==service_sequence&&ops==play_ops);
    arrange_was_running=1;song_ui_prepare_editor();
    assert(FIELD(sequencer_obj,0x1c8,void*)==sequences[3]&&ops==play_ops);
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,service_sequence);
    transport_sequence=127;
    int bar,beat;arrange_play_from=15360;transport_ticks=960;
    int64_t progress,duration;arrange_play_end=23040;
    assert(song_ui_arrange_progress(&progress,&duration)&&progress==16320&&duration==23040);
    assert(song_ui_arrange_position(&bar,&beat)&&bar==4&&beat==1);
    arrange_play_to=23040;transport_ticks=8640;
    assert(song_ui_arrange_progress(&progress,&duration)&&progress==960&&duration==7680);
    assert(song_ui_arrange_position(&bar,&beat)&&bar==4&&beat==1);
    arrange_play_from=arrange_play_to=transport_ticks=arrange_play_end=0;
    song_ui_prepare_editor();assert(FIELD(sequencer_obj,0x1c8,void*)==sequences[3]&&ops==play_ops);
    assert(step_count==1&&steps[0][0]==ARRANGE_SLOT&&song_ui_arrange_playback());
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,sequences[2]);
    song_ui_prepare_editor();assert(arrange_saved_selection==2);
    /* A loop's native selection notification cannot reclaim the editor. */
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,service_sequence);
    song_ui_prepare_editor();assert(FIELD(sequencer_obj,0x1c8,void*)==sequences[2]&&ops==play_ops);
    atomic_store(&shown,1);arrange_open();assert(arrange_cursor==5760&&transport_state==3&&ops==play_ops);
    atomic_store(&shown,0);
    /* Keep the pre-existing stopped restoration proof below as well. */
    arrange_saved_selection=3;FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,service_sequence);
    unsigned char rec[16]={0};rec[8]=0x50;rec[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,0x50,0,1)&&song_ui_button(rec,0));
    rec[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x50,0,0)&&song_ui_button(rec,0));
    arrange_song_restore();pending_row=-1;arrange_play_state=0;
    arrange_sequence_restore_tick();assert(FIELD(sequencer_obj,0x1c8,void*)==service_sequence);
    transport_state=2;arrange_sequence_restore_tick();
    assert(FIELD(sequencer_obj,0x1c8,void*)==sequences[3]&&!atomic_load(&arrange_service_busy));
    /* A user-selected sequence takes precedence over the saved selection. */
    assert(song_ref_any(&saved_ref));arrange_play_commit(&saved_ref,"fixture");
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,sequences[2]);
    arrange_song_restore();arrange_sequence_restore_tick();assert(FIELD(sequencer_obj,0x1c8,void*)==sequences[2]);
    /* Stop can restore Song steps while the editor is already ordinary;
     * a queued native step notification must still be repaired afterwards. */
    assert(song_ref_any(&saved_ref));arrange_play_commit(&saved_ref,"fixture");
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,sequences[2]);
    arrange_song_restore();assert(arrange_restore_selection==2);
    FN(0x13cf750,void(*)(void*,void*))((char*)sequencer_obj+0x178,service_sequence);
    pending_row=-1;arrange_sequence_restore_tick();assert(FIELD(sequencer_obj,0x1c8,void*)==sequences[2]);
    arrange_play_state=0;arrange_epoch=pt_epoch();atomic_store(&arrangement_active,1);
    forget(screen_obj);assert(!screen&&atomic_load(&arrangement_active)&&arrange_detached);
    pt_reset();song_ui_tick();assert(!atomic_load(&arrangement_active)&&!atomic_load(&arrange_return_available));
    /* A deferred restore from an old project must not dereference its sequencer. */
    arrange_restore_selection=3;arrange_restore_epoch=pt_epoch()-1;arrange_restore_sequencer=(void*)1;
    arrange_sequence_restore_tick();assert(arrange_restore_selection<0&&!atomic_load(&arrange_service_busy));
    puts("PASS Arrange transitions: retained screen/session, running return, paired native Record protection, real ARM native sequence property restored after Stop, user selection preserved, stale project discarded");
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
    own_test=1;void*own_song=FIELD(sequencer_obj,0x1270,void*);FIELD(sequencer_obj,0x1270,void*)=NULL;unsigned own_songs=FIELD(sequencer_obj,0x126c,unsigned);FIELD(sequencer_obj,0x126c,unsigned)=0;
    int saved_song_count=step_count;int own_ops=ops;uint64_t own_receipt=pt_serial();
    arrange_cursor=1920;arrange_loop=0;assert(arrange_button(0x52,1));
    assert(own_calls==1&&arrange_own&&arrange_play_state==1&&own_left==0&&own_right==0&&own_at==1920&&arrange_saved_count<0);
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
    assert(pt_serial()==own_receipt&&step_count==saved_song_count&&ops==own_ops&&arrange_saved_count<0);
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
    puts("PASS Arrange UI: real SongScreen overlay, Sequential/Export regression, paired ownership, blocked running entry/play/record, cursor/fader/zoom/scroll, insert/reference copy/rejected overlap, Chop/join/shared history, mute/solo, confirmed deletion, project reset and held releases; native song unchanged. Fixtures; no application build or hardware.");
    return 0;
}
