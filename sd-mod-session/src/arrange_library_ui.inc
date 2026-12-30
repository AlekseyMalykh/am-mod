/* Library modes 11 list, 12 item actions, 13 delete, 14 cleanup,
 * 15 card files, 16 explicit import mapping. */
static int arrange_library_cleanup_all;
enum { LIB_COPY, LIB_LINK, LIB_RENAME, LIB_KEEP, LIB_EXPORT, LIB_IMPORT, LIB_DELETE, LIB_CLEAN, LIB_DELETE_ALL, LIB_ACTION_COUNT };
static const char*const arrange_library_actions[LIB_ACTION_COUNT]={"Insert independent copy","Insert linked reference","Rename selected pattern","Keep / unkeep selected","Export selected to card","Import from card","Delete selected pattern...","Clean unused working patterns...","Delete ALL unused patterns..."};
static int arrange_library_count(void){if(arrange_menu==11)return (int)pt_count()+2;if(arrange_menu==12)return LIB_ACTION_COUNT;if(arrange_menu==15)return arrange_library_file_count;if(arrange_menu==16)return 2;if(arrange_menu==14){int n=0;for(unsigned i=0;i<pt_count();++i){struct pt_library_item e;if(pt_library_info(i,&e)&&(arrange_library_cleanup_all?!e.uses:e.cleanup))++n;}return n;}return 0;}
static void arrange_library_list(void){arrange_menu=11;arrange_pick=arrange_library_selection;if(arrange_pick>=(int)pt_count()+2)arrange_pick=(int)pt_count()+1;arrange_library_receipt=pt_serial();}
static int arrange_library_insert(int linked){struct pt_arr_track t;uint64_t id=0;int ok=pt_library_insert(arrange_library_target,pt_arr_track_at((unsigned)arrange_row,&t)?t.id:0,arrange_cursor,linked,arrange_library_receipt,&id);if(ok){arrange_selected=id;arrange_menu=0;struct pt_arr_clip c;if(pt_arr_clip_by_id(id,&c))arrange_row=arrange_track_index(c.track);}arrange_result(ok);return ok;}
static int arrange_library_review_confirmation(void){
    if(arrange_library_receipt==pt_serial())return 1;
    arrange_library_receipt=pt_serial();arrange_pick=0;
    say("Library changed: review, then B3 confirms");
    report("PATTERN_LIBRARY confirmation refreshed: Store changed, no deletion");return 0;
}
static void arrange_library_removal_result(int ok,unsigned before,int cleanup){
    char line[160];snprintf(line,sizeof line,"PATTERN_LIBRARY %s result=%d before=%u after=%u receipt=%llu current=%llu error=%.70s",cleanup?"cleanup":"delete",ok,before,pt_count(),(unsigned long long)arrange_library_receipt,(unsigned long long)pt_serial(),ok?"none":pt_error());report(line);
    if(ok){unsigned after=pt_count();arrange_library_list();snprintf(line,sizeof line,"Removed %u pattern%s; Shift-minus: Undo",before-after,before-after==1?"":"s");say(line);}else arrange_result(0);
}
static void arrange_library_delete_open(uint64_t id){
    struct pt_library_item e;int index=pt_pattern_index(id);
    if(index<0||!pt_library_info((unsigned)index,&e)){say("Select a pattern first");return;}
    if(e.uses){say("Used in song: remove its blocks first");return;}
    arrange_library_target=id;arrange_library_selection=index;arrange_library_receipt=pt_serial();arrange_menu=13;arrange_pick=0;toast_until=0;
}
static void arrange_library_cleanup_open(int all){
    arrange_library_cleanup_all=all;arrange_library_receipt=pt_serial();arrange_menu=14;arrange_pick=0;toast_until=0;
    int n=arrange_library_count();char line[128];snprintf(line,sizeof line,"PATTERN_LIBRARY cleanup preview all=%d count=%d receipt=%llu",all,n,(unsigned long long)arrange_library_receipt);report(line);
    if(!n){arrange_library_list();say(all?"No unused patterns; song references stay":"No unused working patterns; kept / Parts stay");}
}
static void arrange_library_import_open(void){int n=pt_library_files(arrange_library_files,256);if(n<0)arrange_result(0);else{arrange_library_file_count=n;arrange_menu=15;arrange_pick=0;toast_until=0;if(!n)say("No .ampat files in card / Patterns");}}
static int arrange_library_button(unsigned code,int shifted){
    if(code==0x09&&arrange_menu==11){struct pt_library_item e;if(arrange_pick>=0&&(unsigned)arrange_pick<pt_count()&&pt_library_info((unsigned)arrange_pick,&e))arrange_library_delete_open(e.entry.id);else say("Select a pattern first");return 1;}
    if((code==MINUS||code==PLUS)&&shifted){int ok=pt_history(code==MINUS?-1:1);arrange_library_list();arrange_result(ok);return 1;}
    if(code==B1){if(arrange_menu==11)arrange_menu=0;else if(arrange_menu==16){arrange_menu=15;arrange_pick=(int)arrange_library_target;}else arrange_library_list();return 1;}
    if(code==B2){if(arrange_menu==11){struct pt_library_item e;arrange_library_target=0;if(arrange_pick>=0&&(unsigned)arrange_pick<pt_count()&&pt_library_info((unsigned)arrange_pick,&e))arrange_library_target=e.entry.id;arrange_library_selection=arrange_pick;arrange_menu=12;arrange_pick=arrange_library_target?LIB_COPY:LIB_IMPORT;toast_until=0;arrange_library_receipt=pt_serial();}return 1;}
    if(code!=B3&&code!=0x6f)return 1;
    if(arrange_menu==13||arrange_menu==14){char trace[160];snprintf(trace,sizeof trace,"PATTERN_LIBRARY confirm menu=%d code=%02x candidates=%d receipt=%llu current=%llu",arrange_menu,code,arrange_library_count(),(unsigned long long)arrange_library_receipt,(unsigned long long)pt_serial());report(trace);}
    if(arrange_menu==11){arrange_library_selection=arrange_pick;arrange_library_receipt=pt_serial();if((unsigned)arrange_pick<pt_count()){struct pt_library_item e;if(pt_library_info((unsigned)arrange_pick,&e)){arrange_library_target=e.entry.id;arrange_library_insert(0);}}else if(arrange_pick==(int)pt_count())arrange_library_import_open();else arrange_library_cleanup_open(1);}
    else if(arrange_menu==12){
        if(arrange_pick==LIB_DELETE_ALL){arrange_library_cleanup_open(1);return 1;}
        if(arrange_pick==LIB_CLEAN){arrange_library_cleanup_open(0);return 1;}
        if(arrange_pick==LIB_IMPORT){arrange_library_import_open();return 1;}
        int i=pt_pattern_index(arrange_library_target);struct pt_library_item e;if(i<0||!pt_library_info((unsigned)i,&e)){say("Select a pattern in the library first");return 1;}
        if(arrange_pick==LIB_DELETE)arrange_library_delete_open(e.entry.id);
        else if(arrange_pick==LIB_COPY||arrange_pick==LIB_LINK)arrange_library_insert(arrange_pick==LIB_LINK);
        else if(arrange_pick==LIB_RENAME)arrange_name_begin(1,e.entry.id,e.entry.name);
        else if(arrange_pick==LIB_KEEP){int ok=pt_library_keep(e.entry.id,!e.keep,arrange_library_receipt);if(ok)arrange_library_list();arrange_result(ok);}
        else if(arrange_pick==LIB_EXPORT){char file[96];if(pt_library_export(e.entry.id,arrange_library_receipt,file,sizeof file)){char msg[96];snprintf(msg,sizeof msg,"Saved: Patterns / %.60s",file);say(msg);}else arrange_result(0);}
    }
    else if(arrange_menu==13){if(!arrange_library_review_confirmation())return 1;unsigned before=pt_count();int ok=pt_library_delete(arrange_library_target,arrange_library_receipt);arrange_library_removal_result(ok,before,0);}
    else if(arrange_menu==14){if(!arrange_library_review_confirmation())return 1;unsigned before=pt_count();int ok=arrange_library_cleanup_all?pt_library_cleanup_unused(arrange_library_receipt):pt_library_cleanup(arrange_library_receipt);arrange_library_removal_result(ok,before,1);}
    else if(arrange_menu==15&&arrange_library_file_count){arrange_library_target=(uint64_t)arrange_pick;arrange_menu=16;arrange_pick=0;arrange_library_receipt=pt_serial();}
    else if(arrange_menu==16){uint64_t id=0;int ok=pt_library_import(arrange_library_files[arrange_library_target],arrange_pick==0,arrange_library_receipt,&id);if(ok){arrange_library_selection=pt_pattern_index(id);arrange_library_list();say("Imported and kept in project library");}else arrange_result(0);}
    return 1;
}
static void arrange_library_paint(void*g){char line[128];int n=arrange_library_count(),first=ui_list_first(arrange_pick,n,5);colour(g,0xffaaaaaau);snprintf(line,sizeof line,"%u / 32 patterns",pt_count());text_at(g,line,8,52,210,18,12,0x21);if(n){snprintf(line,sizeof line,"%d / %d",arrange_pick+1,n);text_at(g,line,236,52,76,18,12,0x22);}
    if(arrange_menu==13){int i=pt_pattern_index(arrange_library_target);struct pt_library_item e;colour(g,0xffffffffu);text(g,"Delete this unused pattern?",8,82,304,25,16);if(i>=0&&pt_library_info((unsigned)i,&e)){text(g,e.entry.name,8,111,304,22,14);text(g,e.keep?"Saved template will be removed":"Working pattern will be removed",8,139,304,20,12);}text(g,"B3 delete / B1 cancel / Undo available",8,168,304,20,12);return;}
    if(arrange_menu==14){snprintf(line,sizeof line,arrange_library_cleanup_all?"Delete ALL %d unused patterns?":"Clean %d unused working patterns?",n);colour(g,0xffffc247u);text_at(g,line,8,72,304,20,13,0x21);colour(g,0xffaaaaaau);text_at(g,arrange_library_cleanup_all?"Includes saved / Parts. Used in song stay.":"Used / kept / Parts stay. B3 confirms.",8,94,304,18,12,0x21);first=ui_list_first(arrange_pick,n,3);int seen=0;for(unsigned i=0;i<pt_count();++i){struct pt_library_item e;if(!pt_library_info(i,&e)||(arrange_library_cleanup_all?e.uses:!e.cleanup))continue;if(seen>=first&&seen<first+3){AM_UI_NATIVE_ROW(g,6,119+(seen-first)*23,308,22,seen==arrange_pick,0);colour(g,seen==arrange_pick?0xffffc247u:0xffd0d0d0u);text_at(g,e.entry.name,12,119+(seen-first)*23,296,22,13,0x21);}++seen;}return;}
    for(int i=first;i<n&&i<first+5;++i){int y=76+(i-first)*23;AM_UI_NATIVE_ROW(g,6,y,302,22,i==arrange_pick,0);colour(g,i==arrange_pick?0xffffc247u:0xffd0d0d0u);
        if(arrange_menu==11){if((unsigned)i<pt_count()){struct pt_library_item e;if(!pt_library_info((unsigned)i,&e))continue;snprintf(line,sizeof line,"%s %.30s / %u use%s",e.keep?"*":" ",e.entry.name,e.uses,e.uses==1?"":"s");}else snprintf(line,sizeof line,"%s",i==(int)pt_count()?"Import from card / Patterns":"Delete ALL unused patterns...");}
        else if(arrange_menu==12)snprintf(line,sizeof line,"%s",arrange_library_actions[i]);else if(arrange_menu==15)snprintf(line,sizeof line,"%s",arrange_library_files[i]);else snprintf(line,sizeof line,"%s",i==0?"Import: assign to current kit":"Import: preserve original kit IDs");
        text_at(g,line,11,y,296,23,13,0x21);
    }
    int thumb_offset,thumb=ui_list_thumb(first,n,5,115,&thumb_offset);colour(g,0xff303030u);rect(g,314,76,2,115);colour(g,0xffffc247u);rect(g,314,76+thumb_offset,2,thumb);
    if(arrange_menu==16){colour(g,0xffaaaaaau);text_at(g,"Notes + instrument settings; no sample audio.",8,153,304,18,11,0x21);text_at(g,"Original IDs require the matching project kit.",8,175,304,18,11,0x21);}
    else if(arrange_menu==11&&arrange_pick>=0&&(unsigned)arrange_pick<pt_count()){struct pt_library_item e;if(pt_library_info((unsigned)arrange_pick,&e)){colour(g,0xffaaaaaau);snprintf(line,sizeof line,"%u notes / %.2f bars / %s",e.entry.count,(double)e.entry.length/3840,e.keep?"kept template":e.entry.part?"Part (protected)":"working");text_at(g,line,8,195,304,17,11,0x21);}}
}
