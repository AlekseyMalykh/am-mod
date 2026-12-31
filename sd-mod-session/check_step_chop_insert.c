#define main original_steps_main
#include "check_steps.c"
#undef main

static void check_cursor_fill(const char *state,unsigned expected)
{
    char trace[16384]={0},rect_line[80];
    draw_file=tmpfile();assert(draw_file);step_native_paint(surface,(void*)1);rewind(draw_file);
    assert(fread(trace,1,sizeof(trace)-1,draw_file)>0);fclose(draw_file);draw_file=NULL;
    int pad=pad_step(cursor%16);
    snprintf(rect_line,sizeof(rect_line),"R %d %d 75 22 %08x",4+79*(pad%4),86+25*(3-pad/4),expected);
    assert((!expected||strstr(trace,rect_line))&&strstr(trace,state));
    if(menu==MELODY){
        assert(strstr(trace,"T 222 32 92 21 ")&&!strstr(trace,"T 2 2 102 25 "));
    }
}

int main(int argc,char **argv)
{
    assert(argc==2);load_elf(argv[1],0x1800000000ULL);setup();
    steps=want_steps=1;menu=0;follow=0;grid=2;sound=18;velocity=93;
    /* A different bank and a nonidentity MIDI mapping must keep the sound. */
    FIELD(program,0x12a8+18*4,int)=90;FIELD(program,0x14a8+90*4,int)=18;
    instruments[18]=instrument;
    FIELD(program,0x2808,void*)=instruments;FIELD(program,0x2810,void*)=instruments+128;
    FIELD(instrument,0x22e8,void*)=layer;FIELD(instrument,0x22f0,void*)=layer+sizeof(layer);
    FIELD(layer,0x4a8,void*)=sample_data;FIELD(layer,0x4b0,void*)=sample_refs;FIELD(sample_refs,8,int)=1;
    FN(0xf535c0,void(*)(uint64_t*,const char*))((uint64_t*)(sample_data+0xa8),"Chopped sample");
    FIELD(sample_data,0x130,void*)=slice_data;
    uintptr_t chop_objects[128]={0};
    const unsigned counts[]={1,8,17,128};
    for(unsigned ci=0;ci<4;++ci){
        unsigned chops=counts[ci];
        FIELD(slice_data,0x70,void*)=chop_objects;FIELD(slice_data,0x78,void*)=chop_objects+chops;
        for(unsigned write=0;write<2;++write){
            unsigned code=BUTTON_CHOP;
            atomic_store(&write_armed,write);hold(19);step_native_tick();
            unsigned ink;assert(step_native_button_light(code,&ink)&&ink==2);
            uint64_t before=tree()->size;int added=add_calls,changed=change_calls;
            button(code,1);button(code,0);
            assert(menu==3&&picker_insert&&picker_mode==8&&picker_slice_count==(int)chops);
            assert(picker_chop&&sound==18&&tree()->size==before&&add_calls==added);
            /* Apply without a choice cannot create a default/temporary note. */
            button(0x0e,1);button(0x0e,0);assert(menu==3&&tree()->size==before);
            unsigned chosen=chops-1;picker_base=1+16*(chosen/16);
            unsigned key=chosen%16;
            if(chops%16){
                struct step_event draft=detail_edit;
                step_native_pad(15,step_native_ticket());
                assert(!memcmp(&draft,&detail_edit,sizeof draft)&&!picker_has_choice);
            }
            step_native_pad(key,step_native_ticket());
            assert(picker_has_choice&&tree()->size==before&&add_calls==added);
            assert(audition_event.data[32]==90&&event_choice_value(&audition_event,15)==(int)chops);
            step_native_pad_release(key,step_native_ticket());
            struct step_event inserted=detail_edit;
            button(0x0e,1);button(0x0e,0);
            assert(!menu&&tree()->size==before+1&&add_calls==added+1&&change_calls==changed);
            assert(choose_exact(&inserted)&&event_pad(&inserted)==18&&inserted.time==4560);
            assert(event_choice_value(&inserted,15)==(int)chops&&event_categories(&inserted)==1);
            assert(FIELD(&inserted,0x28,int64_t)==240&&fabsf(FIELD(&inserted,0x10,float)-93.f/127.f)<.0001f);
            /* Chop reopens the inserted C event. Cancel is inert. */
            step_native_tick();button(code,1);button(code,0);
            assert(menu==3&&!picker_insert&&picker_mode==8);
            step_native_pad(0,step_native_ticket());button(0x0c,1);button(0x0c,0);
            assert(!menu&&choose_exact(&inserted)&&tree()->size==before+1);
            assert(erase_note(&inserted));
            button(code,1);button(code,0);assert(menu==3&&picker_insert);
            step_native_pad(0,step_native_ticket());button(0x0c,1);button(0x0c,0);
            assert(!menu&&tree()->size==before&&atomic_load(&write_armed)==write);
        }
    }
    step_native_levels_state(1,1,6);
    step_native_levels_state(0,0,0);
    music_reset();
    for(int mode=MUSIC_MONO;mode<=MUSIC_DEGREES;++mode){
        assert(music_set_sample("Chopped sample",MUSIC_MODE,mode));
        assert(music_set_sample("Chopped sample",MUSIC_ROOT,mode==MUSIC_DEGREES?-1:2));
        assert(music_set_sample("Chopped sample",MUSIC_TRANSPOSE,5));
        hold(19);step_native_tick();button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
        assert(menu==MELODY&&picker_mode==1&&picker_base==-1);
        step_native_pad(9,step_native_ticket());step_native_pad_release(9,step_native_ticket());
        assert(!picker_has_choice&&tree()->size==1&&event_choice_value(&detail_edit,0)==8);
        struct step_event note=detail_edit;
        button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
        assert(!menu&&choose_exact(&note)&&event_categories(&note)==2&&erase_note(&note));
    }
    assert(music_set_sample("Chopped sample",MUSIC_ROOT,2));
    assert(music_set_sample("Chopped sample",MUSIC_MODE,MUSIC_DEGREES));
    struct music_sample cfg;assert(music_get_sample("Chopped sample",&cfg));
    hold(19);step_native_tick();button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    for(unsigned key=0;key<16;++key){
        int expected=0,actual=0;assert(music_layout_pad_pitch(music_light_snapshot(&cfg,0),key,6,&expected));
        assert(picker_pad_value(key,&actual)&&actual==expected);
    }
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    button(BUTTON_MINUS,1);button(BUTTON_MINUS,0);assert(page==0&&cursor==3);
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);assert(page==1&&cursor==19);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    int baseline,raised;
    assert(picker_degrees()&&picker_pad_value(6,&baseline));
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);
    assert(picker_pad_value(6,&raised)&&raised==baseline+12&&cursor==19&&page==1);
    button(BUTTON_MINUS,1);button(BUTTON_PLUS,1);assert(!melody_shift);
    button(BUTTON_PLUS,0);button(BUTTON_MINUS,0);
    assert(picker_pad_value(6,&raised)&&raised==baseline);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    struct step_event plain=make_note(90,4560,.5f);insert_note(&plain);
    hold(19);step_native_tick();button(BUTTON_CHOP,1);button(BUTTON_CHOP,0);
    assert(menu==3&&!picker_insert&&picker_chop);
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);assert(picker_base==17&&page==1);
    button(BUTTON_MINUS,1);button(BUTTON_MINUS,0);assert(picker_base==1&&cursor==19);
    step_native_pad(15,step_native_ticket());event_control(1);
    assert(picker_base==17&&event_choice_value(&detail_edit,15)==17);
    struct step_event slice=detail_edit;
    button(0x0e,1);button(0x0e,0);assert(choose_exact(&slice));
    FIELD(instrument,0x1690,int)=1;
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);assert(menu==MELODY&&picker_mode==1);
    step_native_pad(12,step_native_ticket());struct step_event pitched=detail_edit;
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    assert(choose_exact(&pitched)&&event_choice_value(&pitched,15)==17&&event_categories(&pitched)==3);
    assert(erase_note(&pitched));
    puts("PASS Tune on sliced sample, saved transpose and reference, Degrees with/without root, plain hit to chop 17 to tuned chop");
    /* Reject an Apply if a note appeared in the target after opening. */
    hold(19);step_native_tick();button(BUTTON_CHOP,1);button(BUTTON_CHOP,0);
    assert(menu==3&&picker_insert);step_native_pad(0,step_native_ticket());
    struct step_event other=make_note(90,4560,.5f);insert_note(&other);
    uint64_t occupied=tree()->size;button(0x0e,1);button(0x0e,0);
    assert(!menu&&tree()->size==occupied&&choose_exact(&other));assert(erase_note(&other));
    /* Unsliced sounds keep Tune in Levels and cannot invent 128 chops. */
    FIELD(slice_data,0x78,void*)=chop_objects;hold(19);step_native_tick();
    unsigned ink;assert(step_native_button_light(BUTTON_CHOP,&ink)&&!ink);
    button(BUTTON_CHOP,1);button(BUTTON_CHOP,0);assert(!menu&&!tree()->size);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);assert(menu==MELODY&&!picker_has_choice);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);assert(!menu&&!tree()->size);
    install_draw_stubs();
    for(int i=0;i<5;++i){
        const int halves[]={2,32,33,128,3};
        const char *ranges[]={"1 - 16","1 - 16","17 - 32","49 - 64","1 - 16"};
        const char *values[]={"1","16","16.5","64","1.5"};
        char log[8192]={0},needle[64];
        int saved=grid;grid=i==4?7:2;
        draw_file=tmpfile();assert(draw_file);
        paint_length((void*)1,halves[i]*grid_ticks[grid]/2,1);
        rewind(draw_file);assert(fread(log,1,sizeof(log)-1,draw_file)>0);
        fclose(draw_file);draw_file=NULL;grid=saved;
        assert(strstr(log,ranges[i])&&!strstr(log,"ticks"));
        snprintf(needle,sizeof(needle)," %s\n",values[i]);assert(strstr(log,needle));
        if(i==2)assert(strstr(log,"R 4 81 38 25 "));
        if(i==4)assert(strstr(log,"1 cell = 1/16T")&&strstr(log,"R 83 81 38 25 "));
    }
    puts("PASS Note Length 4x4: 1, 16, 16.5, 64 and triplet 1.5");
    hold(15);step_native_tick();assert(atomic_load(&write_armed));
    button(BUTTON_RECORD,1);button(BUTTON_RECORD,0);
    assert(!atomic_load(&write_armed));
    struct step_event neighbor=make_note(4,15*grid_ticks[grid],.6f);
    insert_note(&neighbor);step_native_tick();
    assert(!slots[15].count&&(other_sound_steps&(1u<<15)));
    check_cursor_fill("WRITE OFF",0xff8c8c8c);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    assert(menu==MELODY&&step_native_button_light(BUTTON_RECORD,&ink)&&!ink);
    check_cursor_fill("WRITE OFF",0xff8c8c8c);
    show_other_sounds=0;check_cursor_fill("WRITE OFF",0xff242424);show_other_sounds=1;
    unsigned starts=audition_starts;
    step_native_pad(7,step_native_ticket());step_native_pad_release(7,step_native_ticket());
    assert(audition_starts==starts+1&&tree()->size==1&&choose_exact(&neighbor));
    button(BUTTON_RECORD,1);button(BUTTON_RECORD,0);
    assert(menu==MELODY&&step_native_button_light(BUTTON_RECORD,&ink)&&ink==1);
    check_cursor_fill("WRITE ON",0xff8c8c8c);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    assert(!menu&&step_native_record_light(&ink)&&ink==1);
    assert(erase_note(&neighbor));step_native_tick();
    unsigned old_write=atomic_load(&write_armed);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    assert(menu==MELODY&&step_native_record_light(&ink)&&ink==1&&tree()->size==0);
    draw_file=tmpfile();assert(draw_file);step_native_paint(surface,(void*)1);rewind(draw_file);
    char trace[16384]={0};assert(fread(trace,1,sizeof(trace)-1,draw_file)>0);
    fclose(draw_file);draw_file=NULL;
    assert(strstr(trace,"16 LEVELS")&&!strstr(trace,"Choice")&&!strstr(trace,"Apply"));
    int cells=0;
    for(char *line=strtok(trace,"\n");line;line=strtok(NULL,"\n")){
        int x,y,w,h;
        if(sscanf(line,"R %d %d %d %d",&x,&y,&w,&h)==4&&w==75&&h==22)++cells;
    }
    assert(cells==16);
    for(int layout=MUSIC_MONO;layout<=MUSIC_DEGREES;++layout){
        assert(music_set_sample(sample_name,MUSIC_MODE,layout));
        int before[16],after;
        for(unsigned j=0;j<16;++j)assert(picker_pad_value(j,&before[j]));
        button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);
        for(unsigned j=0;j<16;++j)assert(picker_pad_value(j,&after)&&after==before[j]+12);
        step_native_requested(0x31,1);
        button(BUTTON_MINUS,1);button(BUTTON_MINUS,0);
        for(unsigned j=0;j<16;++j)assert(picker_pad_value(j,&after)&&after==before[j]+11);
        button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);step_native_requested(0x31,0);
        button(BUTTON_MINUS,1);button(BUTTON_MINUS,0);
        assert(!melody_shift&&cursor==15&&!tree()->size);
    }
    assert(music_set_sample(sample_name,MUSIC_MODE,MUSIC_PIANO));
    unsigned char knob[16]={0};knob[8]=0x10;knob[9]=127;
    step_native_control(knob,step_native_ticket());assert(melody_shift==48);
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);assert(melody_shift==48);
    button(0x0d,1);button(0x0d,0);assert(!melody_shift&&menu==MELODY);
    knob[9]=0;step_native_control(knob,step_native_ticket());assert(melody_shift==-48);
    assert(step_native_reset_knob(0,0)&&!melody_shift);
    int base_pitch=picker_base;
    unsigned key=(unsigned)pad_step(15);
    step_native_pad(key,step_native_ticket());step_native_pad_release(key,step_native_ticket());
    assert(menu==MELODY&&cursor==15&&tree()->size==1&&slots[15].count==1);
    struct step_event first=slots[15].first;
    assert(event_choice_value(&first,0)==base_pitch+(int)key);
    assert(base_pitch+(int)key==2);
    check_cursor_fill("16  +2 E",0);
    FIELD(instrument,0xb98,int8_t)=-6;
    FIELD(layer,0x60,int8_t)=-1;
    check_cursor_fill("16  +2 A",0);
    FIELD(instrument,0xb98,int8_t)=0;FIELD(layer,0x60,int8_t)=0;
    assert(music_set_sample(sample_name,MUSIC_ROOT,-1));
    check_cursor_fill("16  +2\n",0);
    assert(music_set_sample(sample_name,MUSIC_ROOT,2));
    puts("PASS grid note name: Orig D +2 E, negative coarse tuning wraps to A, unknown root numeric only");
    atomic_store(&mod_settings,2u<<MUSIC_SETTING_BLINK); /* no preference directory in fixture */
    palette_at(0);assert((uint32_t)atomic_load(&lights[key])==PAD_SELECT);
    palette_at(500);assert((uint32_t)atomic_load(&lights[key])!=PAD_SELECT||atomic_load(&lights[key])!=pad_light(PAD_SELECT,1.f));
    was_playing=1;play_tick=14*grid_ticks[grid];
    palette_at(0);assert(atomic_load(&lights[pad_step(14)])==pad_light(PAD_PLAYHEAD,1.f));
    assert(atomic_load(&lights[key])==pad_light(PAD_SELECT,1.f));
    play_tick=15*grid_ticks[grid];
    palette_at(500);assert(atomic_load(&lights[key])==pad_light(PAD_PLAYHEAD,1.f));
    palette_at(0);assert(atomic_load(&lights[key])==pad_light(PAD_SELECT,1.f));
    was_playing=0;
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);
    assert(melody_shift==12&&choose_exact(&first)&&picker_pad_for(&first)==-1);
    button(BUTTON_PLUS,1);button(BUTTON_MINUS,1);assert(!melody_shift);
    button(BUTTON_MINUS,0);button(BUTTON_PLUS,0);
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);
    assert(melody_shift==12&&choose_exact(&first));
    event_control(1);assert(cursor==16&&page==1&&menu==MELODY&&!slots[0].count);
    step_native_pad(9,step_native_ticket());step_native_pad_release(9,step_native_ticket());
    assert(tree()->size==2&&slots[0].count==1);
    struct step_event second=slots[0].first;
    assert(second.time==16*grid_ticks[grid]&&event_choice_value(&second,0)==base_pitch+21);
    button(BUTTON_MINUS,1);button(BUTTON_MINUS,0);
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);button(0x0d,1);button(0x0d,0);
    assert(choose_exact(&second)&&!melody_shift&&cursor==16);
    event_control(127);assert(cursor==15&&page==0&&menu==MELODY);
    step_native_pad(5,step_native_ticket());step_native_pad_release(5,step_native_ticket());
    struct step_event fixed=slots[15].first;
    assert(tree()->size==2&&fixed.time==first.time&&event_choice_value(&fixed,0)==base_pitch+5);
    assert(FIELD(&fixed,0x10,float)==FIELD(&first,0x10,float));
    step_native_pad(5,step_native_ticket());assert(tree()->size==2);
    struct step_event extra=make_note(90,first.time+2,.45f);insert_note(&extra);
    step_native_pad(4,step_native_ticket());assert(tree()->size==3&&choose_exact(&fixed)&&choose_exact(&extra));
    button(BUTTON_RECORD,1);button(BUTTON_RECORD,0);
    assert(menu==MELODY&&step_native_record_light(&ink)&&!ink);
    starts=audition_starts;
    step_native_pad(8,step_native_ticket());step_native_pad_release(8,step_native_ticket());
    assert(audition_starts==starts+1&&tree()->size==3&&choose_exact(&fixed)&&choose_exact(&extra));
    event_control(1);starts=audition_starts;
    step_native_pad(1,step_native_ticket());step_native_pad_release(1,step_native_ticket());
    assert(audition_starts==starts+1&&tree()->size==3&&choose_exact(&second));
    event_control(127);button(BUTTON_RECORD,1);button(BUTTON_RECORD,0);
    puts("PASS Seq Rec LED and Write state, preview only on empty, single and chord, grey other-sound cursor fill");
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    assert(!menu&&steps&&cursor==15&&atomic_load(&write_armed)==old_write);
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);assert(page==1);
    button(BUTTON_MINUS,1);button(BUTTON_MINUS,0);assert(page==0);
    assert(erase_note(&extra)&&erase_note(&fixed)&&erase_note(&second));
    hold(15);step_native_tick();
    button(BUTTON_SAMPLE_RECORD,1);button(BUTTON_SAMPLE_RECORD,0);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    assert(menu==MELODY&&step_native_button_light(BUTTON_SAMPLE_RECORD,&ink)&&ink);
    assert(step_native_record_light(&ink)&&!ink);
    check_cursor_fill("TOGGLE",0xff242424);
    step_native_pad(4,step_native_ticket());assert(tree()->size==1);
    struct step_event original=slots[15].first;
    step_native_pad(8,step_native_ticket());assert(tree()->size==1);
    assert(event_choice_value(&slots[15].first,0)==event_choice_value(&original,0)+4);
    button(BUTTON_PLUS,1);button(BUTTON_PLUS,0);
    step_native_pad(8,step_native_ticket());assert(tree()->size==1);
    assert(event_choice_value(&slots[15].first,0)==event_choice_value(&original,0)+16);
    insert_note(&extra);step_native_pad(8,step_native_ticket());assert(tree()->size==2&&erase_note(&extra));
    step_native_pad(8,step_native_ticket());assert(!tree()->size);
    button(BUTTON_SAMPLE_RECORD,1);button(BUTTON_SAMPLE_RECORD,0);
    assert(step_native_button_light(BUTTON_SAMPLE_RECORD,&ink)&&!ink);
    step_native_pad(6,step_native_ticket());assert(!tree()->size);
    button(BUTTON_SAMPLE_RECORD,1);button(BUTTON_SAMPLE_RECORD,0);
    assert(step_native_button_light(BUTTON_SAMPLE_RECORD,&ink)&&ink);
    button(BUTTON_RECORD,1);button(BUTTON_RECORD,0);
    assert(step_native_button_light(BUTTON_SAMPLE_RECORD,&ink)&&!ink&&atomic_load(&write_armed));
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    insert_note(&neighbor);step_native_tick();
    step_native_pad(6,step_native_ticket());step_native_pad_release(6,step_native_ticket());
    assert(tree()->size==2);
    step_native_requested(BUTTON_ERASE,1);button(BUTTON_ERASE,1);
    assert(tree()->size==1&&choose_exact(&neighbor)&&menu==MELODY&&cursor==15);
    step_native_pad(6,step_native_ticket());assert(tree()->size==1);
    step_native_requested(BUTTON_ERASE,0);button(BUTTON_ERASE,0);
    step_native_pad(6,step_native_ticket());step_native_pad_release(6,step_native_ticket());
    struct step_event chordTone=slots[15].first;
    event_choice_set(&chordTone,0,picker_base+8);insert_note(&chordTone);
    button(BUTTON_RECORD,1);button(BUTTON_RECORD,0);assert(!atomic_load(&write_armed));
    step_native_requested(BUTTON_ERASE,1);button(BUTTON_ERASE,1);assert(tree()->size==3);
    step_native_pad(1,step_native_ticket());assert(tree()->size==3);
    step_native_pad(6,step_native_ticket());assert(tree()->size==2&&choose_exact(&chordTone)&&choose_exact(&neighbor));
    step_native_requested(BUTTON_ERASE,0);button(BUTTON_ERASE,0);
    button(BUTTON_ERASE,1);button(BUTTON_ERASE,0);assert(tree()->size==1&&choose_exact(&neighbor));
    button(BUTTON_ERASE,1);button(BUTTON_ERASE,0);assert(tree()->size==1&&erase_note(&neighbor));
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    puts("PASS Erase targets one cursor event, chord by pitch, protects adjacent sound and empty step");
    puts("PASS Sample Record Toggle: add, replace, octave, chord guard, delete, preview, switch to Write");
    puts("PASS 16 Levels cursor overlay, page crossing, persistent insert, retune, repeat and chord protection");
    assert(FIELD(sample_refs,8,int)==1);
    FN(0xf0a290,void(*)(void*))((void*)(sample_data+0xa8));
    puts("PASS empty Steps Chop/Levels insertion: Write On/Off, 1/8/17/128 chops, exact slice/MIDI/time/velocity/gate, staged preview, Apply once, Cancel, reopen Chop, bounds, stale occupied target, unsliced rejection, no source changes");
    return 0;
}
