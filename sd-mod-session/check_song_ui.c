/* Song UI against the pinned ELF: real SongScreen vtable install and real
 * editor-context constructor; the stock Song step builders, list row and
 * graphics are recorded/applied by fixtures. No GUI, no device. */
#define base elf_image
#define main unused_fx_main
#define load load_elf
#include "check_fx_native.c"
#undef main
#undef load
#undef base
#undef FN
#undef FIELD
#define MPC_EARLY_STARTUP 1
#define MPC_MIXER_LIVE 1
#include "src/song_ui.c"
static int sd_ready=1;
int startup_song_export_ready(void){return sd_ready;}
static int fixture_internal_storage;
int internal_storage_enabled(void){return fixture_internal_storage;}
int mixer_stems_available(void){return 1;}
void mixer_stems_arm(int with_fx){(void)with_fx;}
void mixer_stems_disarm(void){}
#include <assert.h>

static void stub(uintptr_t offset,void *fn)
{
    void *page=(void*)((elf_image+offset)&~(uintptr_t)4095);
    assert(!mprotect(page,4096,PROT_READ|PROT_WRITE));
    uint32_t code[]={0x58000050,0xd61f0200};memcpy((void*)(elf_image+offset),code,8);memcpy((void*)(elf_image+offset+8),&fn,8);
    __builtin___clear_cache((char*)(elf_image+offset),(char*)(elf_image+offset+16));
    assert(!mprotect(page,4096,PROT_READ|PROT_EXEC));
}

/* ---- fixture model ---- */
static int steps[64][2],step_count,row;
static unsigned char screen_obj[0x1000],controller_obj[0x400],sequencer_obj[0x1400],song_obj[0x100];
static unsigned char sequences[16][0x490];
static _Alignas(8) unsigned char export_obj[0xd80];
static void *songs[1];
static int ops,last_op,last_step,last_seq,last_rep;
static unsigned export_native_edges;
static void export_forward_probe(void*event){assert(FIELD(event,8,unsigned char)==B1);++export_native_edges;}
static unsigned route_edges;
static void route_forward_probe(void*event){assert(FIELD(event,8,unsigned char)==B2);++route_edges;}
#ifdef MPC_MIDI_TOOLS
static unsigned export_midi_calls;
unsigned step_native_transport_state(void){return 2;}
void*note_native_context(void){return controller_obj;}
int am_midi_file_export(uintptr_t image,void*project,void*things,void*sequence,void*song,char path[512],char error[96]){
 assert(image==elf_image&&project==sequencer_obj&&things==controller_obj);
 assert((sequence&&!song)||(!sequence&&song==song_obj));++export_midi_calls;
 strcpy(path,"/tmp/Export.mid");error[0]=0;return 1;
}
#endif
static void sync_song(void)
{ FIELD(song_obj,0x30,char*)=(char*)steps; FIELD(song_obj,0x38,char*)=(char*)steps+8*step_count; }
static void check_ctx(void **ctx,void *song){ assert(*ctx==sequencer_obj&&song==song_obj); }
static void op_repeats(void **ctx,void *song,long step,int rep)
{ check_ctx(ctx,song);assert(step>=0&&step<step_count);steps[step][1]=rep;++ops;last_op='R';last_step=(int)step;last_rep=rep; }
static void op_clear(void **ctx,void *song)
{ check_ctx(ctx,song);step_count=0;sync_song();++ops;last_op='C'; }
static void op_insert(void **ctx,void *song,long step,int seq,int rep)
{
    check_ctx(ctx,song);assert(step>=0&&step<=step_count&&step_count<64);
    /* The stock follow handshake is armed during the insert. */
    assert(FIELD(controller_obj,0x292,unsigned char)==1&&FIELD(controller_obj,0x294,int)==(int)step);
    memmove(steps[step+1],steps[step],sizeof(steps[0])*(size_t)(step_count-step));
    steps[step][0]=seq;steps[step][1]=rep;++step_count;sync_song();
    ++ops;last_op='I';last_step=(int)step;last_seq=seq;last_rep=rep;
}
static void op_delete(void **ctx,void *song,long step)
{
    check_ctx(ctx,song);assert(step>=0&&step<step_count);
    memmove(steps[step],steps[step+1],sizeof(steps[0])*(size_t)(step_count-step-1));
    --step_count;sync_song();++ops;last_op='D';last_step=(int)step;
}
static int list_row(void *list){ assert(list==screen_obj+0x798); return row; }
static void *sequence_get(void *sequencer,int seq){ assert(sequencer==sequencer_obj&&seq>=0&&seq<16); return sequences[seq]; }
static int song_bars(void *song,void *sequencer)
{ assert(song==song_obj&&sequencer==sequencer_obj); /* lab: 0x29ba240 walks steps via sequencer */int n=0;for(int i=0;i<step_count;++i)n+=FIELD(sequences[steps[i][0]],0x200,int)*steps[i][1];return n; }
static int selected=-1;
static void select_row(void *property,int value){ assert(property==controller_obj+0x168); selected=value; row=value; }
int music_pad_lighting_mode(void){ return 1; }
uint32_t music_user_rgb(unsigned raw){ return 0x101010u*raw; }
int music_sequence_colour(unsigned sequence){ return (int)(sequence%14); }
static int yes(void *p){ (void)p; return 1; }
static int no(void *p){ (void)p; return 0; }
static void noop(void){}
static char drawn[64];
static unsigned stem_help,repeats_label,row_labels,k1_labels;
static int scrollbar_y[2],scrollbar_h[2];static unsigned scrollbar_rects;
static void draw_rect(void*g,int x,int y,int w,int h){
 (void)g;
 if(x==0&&y==0&&w==320&&h==240)scrollbar_rects=0;
 if(x==305&&w==4){assert(y>=67&&h>0&&y+h<=188);assert(scrollbar_rects<2);scrollbar_y[scrollbar_rects]=y;scrollbar_h[scrollbar_rects++]=h;}
}
static void list_bounds(void*p,uint64_t xy,uint64_t wh)
{
    assert(p==screen_obj+0x798&&xy==((uint64_t)LIST_TOP<<32)&&(uint32_t)wh==320);
    FIELD(p,0x2c,int)=(int)(wh>>32);
}
static void string_ctor(uint64_t *s,const char *text)
{
    *s=0;snprintf(drawn,sizeof(drawn),"%s",text);
    repeats_label+=!strcmp(text,"Repeats");
    if(!strcmp(text,"1"))row_labels|=1;
    if(!strcmp(text,"2"))row_labels|=2;
    if(strstr(text,"bars ×2"))row_labels|=4;
    if(!strcmp(text,"Step 2 / 3"))row_labels|=8;
    if(!strcmp(text,"Separate WAVs without mixer FX"))stem_help|=1;
    if(!strcmp(text,"Separate WAVs with mixer FX"))stem_help|=2;
    if(!strcmp(text,"Input (K1)"))++k1_labels;
}

static void button(unsigned code,int down)
{ unsigned char e[16]={0};e[8]=(unsigned char)code;e[9]=(unsigned char)down;assert(song_ui_button(e,1)); }
static void knob(int value)
{ unsigned char e[16]={0};e[8]=K1;e[9]=(unsigned char)value;assert(song_ui_control(e)); }

#ifndef SONG_UI_PROOF_MAIN
#define SONG_UI_PROOF_MAIN main
#endif
int SONG_UI_PROOF_MAIN(int argc,char **argv)
{
    assert(argc==2);setbuf(stdout,NULL);
    struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};
    sigaction(SIGSEGV,&sa,NULL);sigaction(SIGABRT,&sa,NULL);sigaction(SIGILL,&sa,NULL);
    load_elf(argv[1]);song_ui_init(elf_image);

    phase="SongScreen vtable install";
    uintptr_t *vt=(uintptr_t*)(elf_image+SONG_VPTR);
    assert(vt[SLOT_PAINT/8]==elf_image+NATIVE_NOOP&&vt[0]==elf_image+NATIVE_DTOR&&vt[1]==elf_image+NATIVE_DELETE);
    assert(song_ui_install());
    assert(vt[SLOT_PAINT/8]==(uintptr_t)paint&&vt[0]==(uintptr_t)destroy&&vt[1]==(uintptr_t)destroy_delete);
    uintptr_t *ex=(uintptr_t*)(elf_image+EXPORT_VPTR);
    assert(ex[SLOT_PAINT/8]==(uintptr_t)export_paint&&ex[0]==(uintptr_t)export_destroy&&ex[1]==(uintptr_t)export_delete);
    assert(!song_ui_install()); /* second install refuses: slots no longer stock */

    phase="fixtures";
    stub(0x112fd50,(void*)yes);stub(0x112f6b0,(void*)no);stub(0x1149880,(void*)noop);
    stub(0x1160fc0,(void*)list_bounds);
    stub(0x102d5e0,(void*)noop);stub(0x102e000,(void*)draw_rect);stub(0xf535c0,(void*)string_ctor);
    stub(0x1082810,(void*)noop);stub(0x102dca0,(void*)noop);stub(0x10817b0,(void*)noop);
    stub(0x1070d60,(void*)noop);stub(0xf0a290,(void*)noop);
    stub(0x3b71e80,(void*)list_row);stub(0x2909be0,(void*)sequence_get);stub(0x29ba240,(void*)song_bars);
    stub(0x19a20d0,(void*)op_repeats);stub(0x19a3a40,(void*)op_clear);
    stub(0x19a2d20,(void*)op_insert);stub(0x19a1880,(void*)op_delete);
    stub(0x14e19c0,(void*)select_row);
    for(int i=0;i<16;++i)FIELD(sequences[i],0x200,int)=2;
    FIELD(screen_obj,0,uintptr_t)=elf_image+SONG_VPTR;FIELD(screen_obj,0x110,void*)=controller_obj;
    void *list=screen_obj+0x798;
    FIELD(list,0,uintptr_t)=elf_image+SONG_LIST_VPTR;
    FIELD(list,0x24,int)=LIST_TOP;FIELD(list,0x28,int)=320;FIELD(list,0x2c,int)=198;
    FIELD(controller_obj,0x260,void*)=sequencer_obj;FIELD(controller_obj,0x1dc,int)=5;
    songs[0]=song_obj;FIELD(sequencer_obj,0xb38,int)=0;
    FIELD(sequencer_obj,0x1260,void**)=songs;FIELD(sequencer_obj,0x126c,unsigned)=1;
    steps[0][0]=0;steps[0][1]=1;steps[1][0]=1;steps[1][1]=1;steps[2][0]=2;steps[2][1]=1;step_count=3;sync_song();row=1;

#ifdef MPC_PATTERN_TOOLS_TRIAL
    screen=screen_obj;atomic_store(&shown,1);atomic_store(&pads_shown,1);atomic_store(&selected_sequence,5);
    return 0; /* Trial suites reuse native fixtures; legacy Song runs in its separate baseline build. */
#endif
    phase="ownership before the screen is seen";
    assert(!song_ui_owns(PHONE_CONTROLLER,K1,0,1)&&!song_ui_owns(PHONE_BUTTON,B3,1,1));

    phase="paint binds the screen; tick publishes visibility";
    ((void(*)(void*,void*))vt[SLOT_PAINT/8])(screen_obj,(void*)0x10);
    assert(screen==screen_obj&&!drawn[0]); /* nothing drawn until an edit */
    song_ui_tick();assert(song_ui_active()&&song_ui_pads_active()&&song_ui_selected_sequence()==5);
    assert(FIELD(list,0x2c,int)==LIST_BOTTOM-LIST_TOP);
    _Alignas(8) unsigned char song_rows[2][0x100]={0};
    void *row_children[]={song_rows[0],song_rows[1]};
    child_offset=0x40;
    FIELD(list,0x40,void**)=row_children;FIELD(list,0x48,int)=2;FIELD(list,0x4c,int)=2;
    for(unsigned i=0;i<2;++i){
        FIELD(song_rows[i],0,uintptr_t)=elf_image+ROW_VPTR;
        FIELD(song_rows[i],0x18,void*)=list;FIELD(song_rows[i],0x24,int)=(int)i*ROW_HEIGHT;
    }
    steps[1][1]=2;
    paint(screen_obj,(void*)0x10);assert(repeats_label==1&&row_labels==15);
    steps[1][1]=1;child_offset=-1;

    phase="Song navigation clamps to real step rows regardless of repeats";
    steps[1][1]=4;
    unsigned char move[16]={0};move[8]=PLUS;move[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,PLUS,0,1)&&song_ui_button(move,0)&&row==2);
    for(unsigned i=0;i<4;++i)assert(song_ui_button(move,0)&&row==2);
    move[9]=0;assert(song_ui_button(move,0));
    move[8]=DATA_ENCODER;move[9]=127;
    assert(song_ui_owns(PHONE_CONTROLLER,DATA_ENCODER,0,1)&&song_ui_control(move)&&row==1);
    assert(song_ui_control(move)&&row==0);
    assert(song_ui_control(move)&&row==0&&steps[1][1]==4&&!ops);
    steps[1][1]=1;row=1;

    phase="ownership pairing";
    assert(song_ui_owns(PHONE_CONTROLLER,K1,0,1)&&!song_ui_owns(PHONE_CONTROLLER,0x11,0,1));
    assert(!song_ui_owns(PHONE_BUTTON,B3,0,1));          /* plain B3 stays stock Insert */
#ifdef MPC_PATTERN_TOOLS_TRIAL
    assert(song_ui_owns(PHONE_BUTTON,0x0c,1,1));button(B1,0); /* Shortcut owns its paired release. */
#else
    assert(!song_ui_owns(PHONE_BUTTON,0x0c,1,1));        /* Baseline Shift B1 stays native. */
#endif
    assert(song_ui_owns(PHONE_BUTTON,B3,1,1));
    assert(song_ui_owns(PHONE_BUTTON,B3,0,0));           /* Shift released first: up still ours */
    assert(!song_ui_owns(PHONE_BUTTON,B2,0,0));          /* unclaimed up goes native */

    phase="K1 repeats";
    knob(64);assert(!ops);                                 /* baseline only */
    knob(72);assert(ops==1&&last_op=='R'&&last_step==1&&last_rep==3&&steps[1][1]==3);
    knob(70);assert(ops==1);                               /* below one notch */
    knob(10);assert(last_rep==1&&steps[1][1]==1);          /* clamped at x1 */
    int before=ops;knob(6);assert(ops==before);            /* already x1: no command */

    phase="Shift+B2 Clear All asks first; Cancel leaves steps intact";
    before=ops;
    assert(song_ui_owns(PHONE_BUTTON,B2,1,1));button(B2,1);button(B2,0);
    assert(clear_pending&&ops==before);
    knob(72);knob(84);assert(ops==before&&row==1);
    assert(song_ui_owns(PHONE_BUTTON,B1,0,1));button(B1,1);button(B1,0);
    assert(!clear_pending&&ops==before);
    phase="Shift+B3 duplicate";
    steps[1][1]=4;
    song_ui_owns(PHONE_BUTTON,B3,1,1);button(B3,1);button(B3,0);
    assert(last_op=='I'&&last_step==2&&last_seq==1&&last_rep==4&&step_count==4);
    paint(screen_obj,(void*)0x10);assert(!strcmp(drawn,"Step duplicated"));
    toast_until=1;song_ui_tick();assert(!toast_until);
    assert(FIELD(controller_obj,0x292,unsigned char)==0);  /* follow flag restored */
    song_ui_tick();assert(selected==2&&row==2);             /* new step selected after the command */

    phase="Shift+-/+ move";
    row=1;song_ui_owns(PHONE_BUTTON,MINUS,1,1);button(MINUS,1);button(MINUS,0);
    assert(last_op=='I'&&last_step==0&&steps[0][0]==1&&steps[0][1]==4&&steps[1][0]==0&&step_count==4);
    song_ui_tick();assert(selected==0);
    row=3;before=ops;song_ui_owns(PHONE_BUTTON,PLUS,1,1);button(PLUS,1);button(PLUS,0);assert(ops==before); /* last row */
    row=2;song_ui_owns(PHONE_BUTTON,PLUS,1,1);button(PLUS,1);button(PLUS,0);
    assert(steps[3][0]==1&&steps[3][1]==4&&steps[2][0]==2);

    phase="song length limit";
    FIELD(sequences[1],0x200,int)=SONG_BAR_LIMIT;row=3;before=ops;
    song_ui_owns(PHONE_BUTTON,B3,1,1);button(B3,1);button(B3,0);assert(ops==before&&!strcmp(toast,"Song would be too long"));
    knob(64);knob(80);assert(ops==before);

    phase="end-of-song row and empty selection are ignored";
    row=step_count;before=ops;knob(64);knob(90);song_ui_owns(PHONE_BUTTON,B3,1,1);button(B3,1);button(B3,0);assert(ops==before);

    phase="Clear All confirms with plain B3 and submits one native command";
    int old_count=step_count;
    assert(song_ui_owns(PHONE_BUTTON,B2,1,1));button(B2,1);button(B2,0);
    assert(clear_pending&&ops==before);
    unsigned char confirm[16]={0};confirm[8]=B3;confirm[9]=1;
    assert(song_ui_owns(PHONE_BUTTON,B3,0,1)&&song_ui_button(confirm,0));
    assert(!clear_pending&&ops==before+1&&last_op=='C'&&step_count==0);
    confirm[9]=0;assert(song_ui_button(confirm,0));
    step_count=old_count;sync_song();

    phase="Song Export chooser describes both stem modes";
    atomic_store(&export_menu_active,1);
    ((void(*)(void*,void*))vt[SLOT_PAINT/8])(screen_obj,(void*)0x10);
    assert(stem_help==3&&strstr(drawn,"Press: export"));
    for(unsigned choice=0;choice<song_menu_items();++choice){
        atomic_store(&export_choice,choice);scrollbar_rects=0;
        paint(screen_obj,(void*)0x10);
        if(song_menu_items()>4){
            assert(scrollbar_rects==2&&scrollbar_y[0]==67&&scrollbar_h[0]==121);
            if(!choice)assert(scrollbar_y[1]==67);
            if(choice==song_menu_items()-1)assert(scrollbar_y[1]+scrollbar_h[1]==188);
        }else assert(!scrollbar_rects);
    }
    scrollbar_rects=0;atomic_store(&export_choice,0);
    row=1;before=ops;
    assert(song_ui_owns(PHONE_CONTROLLER,K1,0,1));knob(0);knob(80);
    assert(song_ui_owns(PHONE_BUTTON,PLUS,1,1));button(PLUS,1);button(PLUS,0);
    assert(ops==before&&atomic_load(&export_menu_active));
    sd_ready=0;
    drawn[0]=0;paint(screen_obj,(void*)0x10);
    assert(strstr(drawn,"Insert SD card to export"));
    button(B3,1);button(B3,0);
    assert(atomic_load(&export_menu_active)&&!export_route_stage);
    assert(song_export_ready(1));
    sd_ready=1;
    int saved_steps=step_count;step_count=0;sync_song();
    ((void(*)(void*,void*))vt[SLOT_PAINT/8])(screen_obj,(void*)0x10);
    assert(!strcmp(drawn,"Insert a sequence before exporting"));
    button(B3,1);button(B3,0);
    assert(atomic_load(&export_menu_active)&&!export_route_stage);
    step_count=saved_steps;sync_song();
    /* Regression: DATA click confirms choices rather than reaching Song's
     * native name picker. Its release stays owned after the chooser closes. */
    void(*saved_forward)(void*)=forward_native;forward_native=export_forward_probe;
    for(unsigned choice=0;choice<export_items();++choice){
        atomic_store(&export_choice,choice);atomic_store(&export_menu_active,1);export_route_stage=0;
        FIELD(controller_obj,0x1dc,int)=2;
        unsigned edges=export_native_edges;
        unsigned char click[16]={0};click[8]=0x6f;click[9]=1;
        assert(song_ui_owns(PHONE_BUTTON,0x6f,0,1)&&song_ui_button(click,0));
        unsigned kind=export_kind(choice);
        if(!export_future(kind))assert(!atomic_load(&export_menu_active)&&export_route_stage==1&&export_route_choice==kind&&export_native_edges==edges+2);
        else{
            assert(atomic_load(&export_menu_active)&&!export_route_stage&&export_native_edges==edges);
            assert(!strcmp(toast,"Available in future releases"));
            unsigned char confirm_future[16]={0};confirm_future[8]=B3;confirm_future[9]=1;
            assert(song_ui_button(confirm_future,0)&&atomic_load(&export_menu_active)&&!export_route_stage&&export_native_edges==edges);
            confirm_future[9]=0;assert(song_ui_button(confirm_future,0));
        }
#ifdef MPC_MIDI_TOOLS
        assert(!export_midi_calls);
#endif
        click[9]=0;assert(song_ui_owns(PHONE_BUTTON,0x6f,0,0)&&song_ui_button(click,0)&&!song_ui_owns(PHONE_BUTTON,0x6f,0,0));
        export_route_stage=0;
    }
    forward_native=saved_forward;atomic_store(&export_choice,0);
    assert(export_kind(0)==0&&export_kind(1)==2&&export_kind(2)==3&&export_kind(3)==1&&export_kind(4)==4&&export_kind(5)==5);
    puts("PASS Export DATA/B3: Mixdown and Stems active; Sequence/MIDI last, labelled future and cannot start native or file export");
    atomic_store(&export_menu_active,0);

    phase="Song Export binds its name editor before TextEditor paint";
    /* Acknowledged native transitions need no elapsed-time delay. */
    void(*route_saved_forward)(void*)=forward_native;forward_native=route_forward_probe;
    export_route_stage=1;export_route_choice=0;export_route_since=now_ms();
    song_export_route_tick(1,0);assert(export_route_stage==1&&!route_edges);
    song_export_route_tick(0,0);assert(export_route_stage==2&&route_edges==2);
    song_export_route_tick(0,1);assert(!export_route_stage&&route_edges==4&&atomic_load(&stems_name_stage)==1);
    atomic_store(&stems_name_stage,0);atomic_store(&export_name_kind,0);forward_native=route_saved_forward;
    puts("PASS Export routing: screen acknowledgement advances immediately; matched edges; no fixed popup delay");
    FIELD(export_obj,0,uintptr_t)=elf_image+EXPORT_VPTR;
    export_paint(export_obj,NULL);
    export_route_stage=2;drawn[0]=0;export_paint(export_obj,(void*)0x10);
    assert(strstr(drawn,"Opening name editor"));export_route_stage=0;
    puts("PASS old native export screen covered during routing; native naming tested below");
    atomic_store(&stems_name_stage,1);
    assert(!song_ui_stems_name_editor());
    FIELD(export_obj,0xa38,uintptr_t)=elf_image+0x6e18e20;
    assert(song_ui_stems_name_editor()==export_obj+0xa38);
    song_ui_stems_name_opened();
    FIELD(export_obj,0x28,int)=320;FIELD(export_obj,0x2c,int)=240;
    FIELD(export_obj,0xa38+0x18,void*)=export_obj;
    song_ui_stems_name_modal_attach(export_obj+0xa38);
    assert(stems_modal_root==export_obj);
    unsigned before_k1=k1_labels;
    export_paint(export_obj,(void*)0x10);
    assert(k1_labels==before_k1+1);
    song_ui_stems_input_mode(1);export_paint(export_obj,(void*)0x10);
    assert(k1_labels==before_k1+2);
    unsigned char storage_knob[16]={0};storage_knob[8]=0x12;
    assert(song_ui_owns(PHONE_CONTROLLER,0x12,0,1)&&song_ui_control(storage_knob));
    assert(!song_ui_stems_name_editor());
    song_ui_stems_name_closed();
    atomic_store(&stems_name_stage,1);fixture_internal_storage=1;song_ui_stems_name_opened();
    assert(!song_ui_owns(PHONE_CONTROLLER,0x12,0,1)&&!song_ui_control(storage_knob));
    song_ui_stems_name_closed();fixture_internal_storage=0;
    for(unsigned retry=0;retry<3;++retry){
        atomic_store(&stems_name_stage,1);atomic_store(&export_name_kind,1);song_ui_stems_name_opened();song_ui_stems_input_mode(1);
        assert(atomic_load(&stems_modal_pads)==1&&song_ui_stems_modal_visible());
        song_ui_stems_name_button(0x0c,1);assert(!song_ui_stems_name_pending()&&!song_ui_stems_name_active());
        song_ui_stems_name_closed();assert(!song_ui_stems_modal_visible()&&!atomic_load(&stems_modal_pads)&&!atomic_load(&export_name_kind));
    }
    puts("PASS Export naming Cancel/reopen: independent modal sessions, pad mode available again, no stale pending export or footer");
    export_forget(export_obj);

    phase="screen destruction";
    forget(screen_obj);assert(!song_ui_active()&&!screen);
    assert(!song_ui_owns(PHONE_CONTROLLER,K1,0,1)&&!song_ui_owns(PHONE_BUTTON,B3,1,1));

    puts("PASS Song UI: real SongScreen vtable install/refusal and editor context; K1 repeats with clamp, Shift+B2 confirmed Clear All, Shift+B3 duplicate, Shift+-/+ move through stock Song step builders with selection follow, length limit, end row, paired button ownership and screen lifetime; fixture model/graphics, no hardware");
    return 0;
}
