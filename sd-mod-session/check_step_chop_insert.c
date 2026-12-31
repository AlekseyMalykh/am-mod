#define main original_steps_main
#include "check_steps.c"
#undef main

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
        assert(menu==3&&picker_insert&&picker_mode==1&&picker_base==-1);
        step_native_pad(9,step_native_ticket());step_native_pad_release(9,step_native_ticket());
        assert(picker_has_choice&&event_choice_value(&detail_edit,0)==8);
        struct step_event note=detail_edit;
        button(0x0e,1);button(0x0e,0);
        assert(!menu&&choose_exact(&note)&&event_categories(&note)==2&&erase_note(&note));
    }
    assert(music_set_sample("Chopped sample",MUSIC_ROOT,2));
    struct music_sample cfg;assert(music_get_sample("Chopped sample",&cfg));
    hold(19);step_native_tick();button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);
    for(unsigned key=0;key<16;++key){
        int expected=0,actual=0;assert(music_layout_pad_pitch(music_light_snapshot(&cfg,0),key,6,&expected));
        assert(picker_pad_value(key,&actual)&&actual==expected);
    }
    button(0x0c,1);button(0x0c,0);
    struct step_event plain=make_note(90,4560,.5f);insert_note(&plain);
    hold(19);step_native_tick();button(BUTTON_CHOP,1);button(BUTTON_CHOP,0);
    assert(menu==3&&!picker_insert&&picker_chop);
    step_native_pad(15,step_native_ticket());event_control(1);
    assert(picker_base==17&&event_choice_value(&detail_edit,15)==17);
    struct step_event slice=detail_edit;
    button(0x0e,1);button(0x0e,0);assert(choose_exact(&slice));
    FIELD(instrument,0x1690,int)=1;
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);assert(menu==3&&picker_mode==1);
    step_native_pad(12,step_native_ticket());struct step_event pitched=detail_edit;
    button(0x0e,1);button(0x0e,0);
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
    button(BUTTON_LEVELS,1);button(BUTTON_LEVELS,0);assert(menu==3&&picker_insert&&picker_mode==1);
    button(0x0c,1);button(0x0c,0);assert(!menu&&!tree()->size);
    assert(FIELD(sample_refs,8,int)==1);
    FN(0xf0a290,void(*)(void*))((void*)(sample_data+0xa8));
    puts("PASS empty Steps Chop/Levels insertion: Write On/Off, 1/8/17/128 chops, exact slice/MIDI/time/velocity/gate, staged preview, Apply once, Cancel, reopen Chop, bounds, stale occupied target, unsliced rejection, no source changes");
    return 0;
}
