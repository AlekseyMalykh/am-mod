/* Regression: same carrier, three pitches; inspect the saved-block painter,
 * then save/reset/load the actual Store archive and inspect it again. */
static unsigned preview_binding_enabled;
int am_synth_archive_snapshot(struct am_synth_binding*b,uint64_t*r,unsigned*m){
    if(!preview_binding_enabled)return 0;
    memset(b,0,sizeof *b);strcpy(b->program_key,"preview-synth");b->carrier=127;*r=1;*m=AM_SYNTH_ARCHIVE_KNOWN;return 1;
}
static char preview_patterns[65536],preview_song[65536];
static void preview_write(void*a,const char*key,const void*value){
    (void)a;const char*data;size_t len;memcpy(&data,value,sizeof data);memcpy(&len,(const char*)value+8,8);
    assert(len<65536);char*dst=!strcmp(key,"amPatternsV1")?preview_patterns:preview_song;
    memcpy(dst,data,len);dst[len]=0;
}
static void preview_original(void*a,void*b){(void)a;(void)b;}
static unsigned char preview_wrapper[4][16],preview_archive[0x158],preview_frame[0x38],preview_members[96];
static void preview_string(void*p,const char*s){uint32_t len=(uint32_t)strlen(s);unsigned short flags=1u<<10;
    memcpy(p,&len,4);memcpy((char*)p+8,&s,8);memcpy((char*)p+22,&flags,2);
}
static int preview_read(void*a,void*b){(void)a;(void)b;pt_archive_load(NULL,preview_wrapper,preview_original);return 1;}
static void preview_roundtrip(void){
    stub(0x1d27d90,(void*)preview_write);pt_archive_save(NULL,NULL,preview_original);assert(preview_patterns[0]&&preview_song[0]);
    for(unsigned i=0;i<4;++i){void*next=i==3?(void*)preview_archive:(void*)preview_wrapper[i+1];memcpy(preview_wrapper[i]+8,&next,8);}
    uintptr_t end=(uintptr_t)preview_frame+0x38;memcpy(preview_archive+0x150,&end,8);unsigned one=1;memcpy(preview_frame+0x30,&one,4);
    preview_string(preview_members,"amPatternsV1");preview_string(preview_members+24,preview_patterns);
    preview_string(preview_members+48,"amArrangementV1");preview_string(preview_members+72,preview_song);
    uintptr_t from=(uintptr_t)preview_members,to=from+96;memcpy(preview_frame,&from,8);memcpy(preview_frame+8,&to,8);
    pt_reset();pt_expect_epoch(0);assert(pt_archive_read(NULL,NULL,preview_read));
}
static void check_pitch_preview(void){
    phase="Saved Synth thumbnail retains melody through archive reload";
    pt_reset();pt_expect_epoch(0);preview_binding_enabled=1;
    struct step_event events[3]={0};const int tunes[]={-12,7,0};const int64_t gates[]={480,720,240};
    for(unsigned i=0;i<3;++i){struct step_event*e=events+i;e->type=3;e->time=i*960;float v=.7f;
        memcpy(e->data,&v,4);memcpy(e->data+24,gates+i,8);e->data[32]=35;e->data[34]=100;
        FN(0x27e4400,void(*)(void*,int,int,int))(e->data+4,0,0,tunes[i]);
    }
    struct pt_arrangement a;assert(pt_arr_info(&a));uint64_t id;
    assert(pt_arr_record_synth(0,0,3840,events,3,"preview-synth",127,pt_epoch(),a.revision,&id));
    for(unsigned pass=0;pass<2;++pass){struct pt_arr_clip clip;assert(pt_arr_clip_by_id(id,&clip));
        const struct arrange_notes*n=arrange_notes_for(clip.pattern);
        assert(n&&n->melodic&&n->count==3&&n->low==48&&n->high==67);
        for(unsigned i=0;i<3;++i)assert(n->pad[i]==60+tunes[i]&&n->duration[i]==gates[i]);
        arrange_left=0;arrange_span=3840;preview_note_probe=1;preview_note_count=0;
        arrange_draw_notes((void*)0x10,&clip,72,312,80,40,0xffc247);preview_note_probe=0;
        assert(preview_note_count==3&&preview_note_y[0]>preview_note_y[2]&&preview_note_y[2]>preview_note_y[1]);
        assert(preview_note_w[1]>preview_note_w[0]&&preview_note_w[0]>preview_note_w[2]);
        if(!pass)preview_roundtrip();
    }
    /* A lost/foreign binding must invalidate the melodic cache. */
    struct pt_arr_clip clip;assert(pt_arr_clip_by_id(id,&clip));preview_binding_enabled=0;
    const struct arrange_notes*n=arrange_notes_for(clip.pattern);assert(n&&!n->melodic&&n->low==127&&n->high==127);
    preview_binding_enabled=1;n=arrange_notes_for(clip.pattern);assert(n&&n->melodic&&n->low==48);
    /* Reset may reuse pattern id and revision: no old project's notes survive. */
    pt_reset();pt_expect_epoch(0);assert(pt_arr_info(&a));
    assert(pt_arr_record_synth(0,0,3840,events+1,1,"preview-synth",127,pt_epoch(),a.revision,&id));
    assert(pt_arr_clip_by_id(id,&clip));n=arrange_notes_for(clip.pattern);assert(n&&n->count==1&&n->low==67&&n->high==67);
    preview_binding_enabled=0;pt_reset();pt_expect_epoch(0);
    puts("PASS saved MIDI preview: three pitches and gate widths before/after archive Save/Reset/Load; pad fallback, binding and project cache invalidation");
}
