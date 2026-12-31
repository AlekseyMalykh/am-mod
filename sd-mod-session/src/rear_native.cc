#ifdef MPC_PCM_CONTINUITY
#include "audio_continuity.h"
#endif
#include "native_command_table.h"
#include "record_memory.h"
static void rear_pad_freeze_context_dead(void*);
static int rear_rendered_sample_apply(const char*,unsigned,uint64_t);
static void rear_arrange_export_context_dead(void*);
extern "C" uint64_t pt_epoch(void);
struct RearAssignmentHistoryTag {};
#include "rear_native.h"
#ifdef MPC_SAMPLE_LIVE_TUNER
#include "sample_live_tuner.h"
#endif
#include "freeze_resources.h"
#include "pad_freeze_native.h"
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record_native.h"
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record_ui.h"
#endif
#endif
#ifdef MPC_MULTI_INPUT_STAGE1
#include "source_channel.h"
#include "source_input.h"
extern "C" unsigned music_fx_mode_active(void);
#endif
#ifdef MPC_MIXER_LIVE
#include "input_fx.h"
#endif
#include "resample_queue.h"
#include "pad_resample_commit.h"
#include "pad_commit_group.h"
#include "pad_assignment.h"
#include "step_native.h"
extern "C" {
#include "workflow_ui.h"
}
#include <atomic>
#include <memory>
#include <mutex>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <ctime>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define FIELD(p,o,T) (*reinterpret_cast<T *>(reinterpret_cast<char *>(p)+(o)))
extern "C" int am_synth_active(void) __attribute__((weak));
extern "C" unsigned am_synth_param_get(unsigned) __attribute__((weak));
extern "C" int am_synth_direct_out(void) __attribute__((weak));
extern "C" unsigned input_fx_mode(void) __attribute__((weak));
extern "C" void input_fx_set_mode(unsigned) __attribute__((weak));
extern "C" int am_synth_mic_muted(void) __attribute__((weak));
extern "C" void am_synth_render_add(float *,float *,unsigned) __attribute__((weak));
extern "C" void pad_source_layer_sample(void *,int,uintptr_t *,uintptr_t);
extern "C" void rear_load_sample(void *,const uint64_t *,uintptr_t *,uintptr_t,float);
#ifdef MPC_RECORD_DIAGNOSTICS
#include "record_probe.inc"
#endif
namespace {
uintptr_t image;
struct Session;
std::atomic<Session *> session{nullptr};
std::atomic<unsigned> input_active{0}, monitor_active{0};
extern "C" int song_ui_arrange_audio_monitoring(void) __attribute__((weak));
static bool external_monitor_allowed(int mode,int record_visible){
    return mode==2||(mode==1&&(record_visible||(song_ui_arrange_audio_monitoring&&song_ui_arrange_audio_monitoring())));
}
std::atomic<unsigned> external_monitor_audible{1};
std::atomic<float> synth_main_gain{1.f}; /* master volume for the synth's direct output (unknown reads as full) */
float synth_current_gain = 1.f;
float raw[2][8192];
float monitoring[2][8192],mixed_input[2][8192];
thread_local void *monitor_feedback_blocked = nullptr;

template<class T> T native(uintptr_t offset) { return reinterpret_cast<T>(image + offset); }
void monitor_feedback(void *properties, unsigned enabled) {
    // Native feedback mirrors the recorder's monitor switch to Off or On,
    // preserving Auto. The custom mix temporarily owns that switch.
    if (properties == monitor_feedback_blocked || FIELD(properties,0x98,int) == 1) return;
    native<void(*)(void *,unsigned)>(0x15636c0)(static_cast<char *>(properties)+0x48,(enabled & 0xffu) << 1);
}

bool install_monitor_feedback() {
    constexpr uint32_t expected[] = {
        0xd503245f,0xb9409802,0x12001c21,0x7100045f,0x54000080,0x531f7821,0x91012000,0x1400033d
    };
    auto *entry = reinterpret_cast<unsigned char *>(image + 0x15629b0);
    if (std::memcmp(entry,expected,sizeof(expected)) != 0) return false;
    auto *page = reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(entry) & ~uintptr_t(4095));
    if (mprotect(page,4096,PROT_READ|PROT_WRITE) != 0) return false;
    // BTI followed by a jump through the address stored at entry + 16.
    constexpr uint32_t jump[] = {0xd503245f,0x58000070,0xd61f0200,0xd503201f};
    const auto callback = reinterpret_cast<uintptr_t>(monitor_feedback);
    std::memcpy(entry,jump,sizeof(jump));
    std::memcpy(entry+sizeof(jump),&callback,sizeof(callback));
    __builtin___clear_cache(reinterpret_cast<char *>(entry),reinterpret_cast<char *>(entry+24));
    if (mprotect(page,4096,PROT_READ|PROT_EXEC) != 0) _exit(121);
    return true;
}

void *lookup(void *services, uintptr_t type) {
    if (!services) return nullptr;
    void *lock = static_cast<char *>(services) + 0x38;
    if (native<int(*)(void *)>(0xb51828)(lock)) return nullptr;
    void *value = nullptr;
    try { auto **entry = native<void **(*)(void *,const uintptr_t *)>(0x143ad50)(services,&type); if (entry) value = *entry; }
    catch (...) {}
    native<void(*)(void *)>(0xb51808)(lock);
    return value;
}
struct Session {
    void *copy, *services, *properties_input = nullptr, *recorder = nullptr, *loader = nullptr;
    resample_queue *queue = nullptr;
    std::atomic<bool> live{true}, busy{false};
    std::atomic<uint64_t> epoch{1};
    std::atomic<unsigned> command{0}, status{0}, occupied{0};
    std::atomic<unsigned> phase{0}, stop_requested{0};
    std::atomic<int> source{-1}, monitor{0};
    bool monitor_suppressed = false;
    bool looked_up = false;
    unsigned overwrite = 0, mode = 0, targets[3]{};
    void *properties = nullptr, *program = nullptr, *pool = nullptr;
    uint64_t start_epoch = 0;
    uintptr_t before[3][8]{};
#ifdef MPC_MULTI_INPUT_STAGE3
    bool multirecord=false;
    Session*parent=nullptr;
    std::atomic<Session*> children[3]{};
    std::atomic<unsigned> independent{0},groups{0},finish_all{0},target_pad{128};
    unsigned context_id=0,source_rows=0;
    unsigned destinations=0;
    int start_source=-1;
    sample_record_config record_config{};
    sample_record_take_info take_info{};
    sample_record_segment loop_segment{};
    int64_t result_tick=-1;
    std::atomic<unsigned> record_complete{0};
    std::atomic<unsigned> cancel_requested{0};
    uint64_t requested_epoch=0;
#endif
    std::mutex message_mutex;
    char message[128]{};
};
void message(Session *s, unsigned status, const char *text) {
    { std::lock_guard<std::mutex> lock(s->message_mutex); std::snprintf(s->message,sizeof(s->message),"%s",text); }
    s->status.store(status,std::memory_order_release);
#ifdef MPC_MULTI_INPUT_STAGE3
    if(s->parent)message(s->parent,status,text);
#endif
}
bool model(Session *s) {
#ifdef MPC_MULTI_INPUT_STAGE3
    if(s->parent&&(!s->parent->live.load()||s->parent->epoch.load()!=s->start_epoch))return false;
#endif
    if (!s->live.load(std::memory_order_acquire) || s->epoch.load() != s->start_epoch) return false;
    void *things = FIELD(s->copy,0x78,void *);
    return things && FIELD(s->copy,0xc8,void *) == s->properties &&
        FIELD(things,0xb8,void *) == s->program && FIELD(s->properties,0x1278,void *) == s->pool;
}
bool selected_channel(unsigned mode, unsigned channel) {
    return channel<2&&(mode == REAR_DUAL || ((mode == REAR_LEFT || mode == REAR_MIX) && !channel) || (mode == REAR_RIGHT && channel));
}
bool selected_target(Session*s,unsigned target){
#ifdef MPC_MULTI_INPUT_STAGE3
    if(s->multirecord)return target<s->destinations;
#endif
    return selected_channel(s->mode,target);
}
void *find_recorder(void *copy) {
    void *registry=FIELD(copy,0x98,void *);
    if(!registry)return nullptr;
    void *stack[32];unsigned count=0,seen=0;
    void *node=FIELD(registry,0x168,void *);
    while(node||count){
        while(node){if(count==32||++seen>256)return nullptr;stack[count++]=node;node=FIELD(node,0x10,void *);}
        node=stack[--count];void *mode=FIELD(node,0x28,void *);
        if(mode&&FIELD(mode,0,uintptr_t)==image+0x6d8df40)return FIELD(mode,0xe8,void *);
        node=FIELD(node,0x18,void *);
    }
    return nullptr;
}
bool same_targets(Session *s) {
    for (unsigned ch = 0; ch < 3; ++ch) {
        if (!selected_target(s,ch)) continue;
        void *instrument = native<void *(*)(void *,int)>(0x286bbe0)(s->program,(int)s->targets[ch]);
        if (!instrument || FIELD(instrument,0x2310,void *) != s->program) return false;
        for (unsigned layer = 0; layer < 8; ++layer) {
            uintptr_t sample[2]{}; pad_source_layer_sample(instrument,(int)layer,sample,image+0x2803b90);
            bool same = sample[0] == s->before[ch][layer]; pad_assignment_release(image,sample);
            if (!same) return false;
        }
    }
    return true;
}
struct Assignment {
    alignas(8) unsigned char header[0x50]{};
    NativeCommandTable<RearAssignmentHistoryTag> table;
    Session *session;
    std::shared_ptr<Session> owned_session;uint64_t rendered_epoch=0;
    void *copy, *properties, *program, *pool;
    uint64_t epoch;
    pad_resample_commit *parts[3]{};
    unsigned count = 0;
    bool quarantined = false;
    explicit Assignment(Session *s,const char*label="Record Inputs"): session(s),copy(s->copy),properties(s->properties),program(s->program),pool(s->pool),epoch(s->start_epoch) {
        uint64_t title = 0;
        native<void(*)(void *,const char *)>(0xf535c0)(&title,label);
        try { native<void(*)(void *,const uint64_t *,int,int)>(0x19c9850)(this,&title,1,0); }
        catch (...) { native<void(*)(void *)>(0xf0a290)(&title); throw; }
        native<void(*)(void *)>(0xf0a290)(&title);
        table.init(image);
    }
    ~Assignment() {
        for (unsigned n = 0; n < count; ++n) pad_commit_destroy(parts[n]);
        native<void(*)(void *)>(0xf0a290)(header+0x38);
        native<void(*)(void *)>(0xf0a290)(header+0x30);
        native<void(*)(void *)>(0x236f110)(header+8);
    }
};
int valid_assignment(void *p, pad_commit_operation) {
    auto *a = static_cast<Assignment *>(p);
    if(a->rendered_epoch&&pt_epoch()!=a->rendered_epoch)return 0;
    if (!a->session->live.load() || a->session->epoch.load() != a->epoch) return 0;
#ifdef MPC_MULTI_INPUT_STAGE3
    if(a->session->parent&&(!a->session->parent->live.load()||a->session->parent->epoch.load()!=a->epoch))return 0;
#endif
    void *things = FIELD(a->copy,0x78,void *);
    return things && FIELD(a->copy,0xc8,void *) == a->properties && FIELD(things,0xb8,void *) == a->program && FIELD(a->properties,0x1278,void *) == a->pool;
}
int undo(Assignment *a) noexcept {
    int recovery=a->quarantined;int result=pad_commit_group_undo(a->parts,a->count,&recovery);a->quarantined=recovery!=0;return result;
}
int perform(Assignment *a) noexcept {
    int recovery=a->quarantined;int result=pad_commit_group_apply(a->parts,a->count,&recovery);a->quarantined=recovery!=0;return result;
}
void dispose(Assignment *a) noexcept {
    if (a->quarantined) {
        message(a->session,3,"Assignment rollback needs recovery; recorded files retained");
        return;
    }
    delete a;
}
bool assign(Session *s) {
    if (!model(s) || !same_targets(s)) {
        std::fprintf(stderr,"REAR_ASSIGN stale project or destination\n");
        return false;
    }
    auto command = std::shared_ptr<Assignment>(new Assignment(s),dispose);
    command->table[0] = reinterpret_cast<uintptr_t>(dispose);
    command->table[1] = reinterpret_cast<uintptr_t>(dispose);
    command->table[8] = reinterpret_cast<uintptr_t>(perform);
    command->table[9] = reinterpret_cast<uintptr_t>(undo);
    FIELD(command.get(),0,uintptr_t *) = command->table.data();
    pad_commit_context context{image,s->properties,s->program,FIELD(s->copy,0x70,void *),s->pool,command.get(),valid_assignment,nullptr,nullptr};
    for (unsigned ch = 0; ch < 3; ++ch) {
        if (!selected_target(s,ch)) continue;
        uint64_t file = 0; uintptr_t sample[2]{};
        const char*path=rear_record_file(ch);uint64_t expected_frames=rear_record_frames();int expected_channels=s->mode==REAR_MIX?2:1;
#ifdef MPC_MULTI_INPUT_STAGE3
        if(s->multirecord){path=s->record_config.loop_count?s->loop_segment.paths[ch]:sample_record_file(ch);expected_frames=s->record_config.loop_count?s->loop_segment.frames:sample_record_frames();expected_channels=2;}
#endif
        native<void(*)(void *,const char *)>(0xf535c0)(&file,path);
        try { rear_load_sample(s->loader,&file,sample,image+0x1df3db0,44100.f); }
        catch (...) { native<void(*)(void *)>(0xf0a290)(&file); pad_assignment_release(image,sample); std::fprintf(stderr,"REAR_ASSIGN loader threw\n"); return false; }
        native<void(*)(void *)>(0xf0a290)(&file);
        void *loaded = reinterpret_cast<void *>(sample[0]);
        bool metadata = loaded && FIELD(loaded,0x130,void *);
        int channels = metadata ? native<int(*)(void *)>(0x2941f70)(loaded) : 0;
        int frames = metadata ? native<int(*)(void *)>(0x2941f80)(loaded) : 0;
        bool correct = channels == expected_channels && frames > 0 && (uint64_t)frames == expected_frames;
        auto *part = correct ? pad_commit_prepare(&context,sample,s->targets[ch],(s->overwrite >> ch)&1) : nullptr;
        pad_assignment_release(image,sample);
        if (!part) {
            std::fprintf(stderr,"REAR_ASSIGN rejected channel=%u loaded=%d channels=%d frames=%d expected=%llu\n",
                         ch,loaded!=nullptr,channels,frames,(unsigned long long)expected_frames);
            return false;
        }
        command->parts[command->count++] = part;
    }
    int result = command->count ? native<int(*)(void *,const void *)>(0x19d0a00)(FIELD(s->copy,0x68,void *),&command) : -1;
    std::fprintf(stderr,"REAR_ASSIGN destinations=%u result=%d\n",command->count,result);
    return result == 0;
}
#ifdef MPC_MULTI_INPUT_STAGE3
struct RecordContext {unsigned previous;explicit RecordContext(unsigned id):previous(sample_record_context(id)){}~RecordContext(){sample_record_context(previous);}};
#endif
int guarded_tick(void*);
struct RenderedPadRequest {std::atomic<int>state{0};char path[1600]{};unsigned pad=128;uint64_t epoch=0;};
RenderedPadRequest rendered_pad_request;
static void rendered_pad_request_tick(){int queued=1;if(!rendered_pad_request.state.compare_exchange_strong(queued,3,std::memory_order_acq_rel))return;
 int ok=rear_rendered_sample_apply(rendered_pad_request.path,rendered_pad_request.pad,rendered_pad_request.epoch);
 rendered_pad_request.state.store(ok?2:-1,std::memory_order_release);
}
int owner_tick(void *p) {
    rendered_pad_request_tick();
    auto *s = static_cast<Session *>(p);
    unsigned command = s->command.exchange(0);
    if (!s->live.load()) return 0;
#ifdef MPC_MULTI_INPUT_STAGE3
    if(s->independent.load(std::memory_order_acquire)){
        unsigned busy=0,n=s->groups.load(std::memory_order_acquire);
        for(unsigned g=0;g<n;++g){auto*child=s->children[g].load(std::memory_order_acquire);if(!child)continue;
            RecordContext scope(child->context_id);guarded_tick(child);busy|=child->busy.load();}
        s->busy.store(busy!=0,std::memory_order_release);return 0;
    }
#endif
#ifdef MPC_RECORD_DIAGNOSTICS
    if(command==3){record_probe_snapshot(image,s->copy);return 0;}
#endif
    if (command == 1) {
        if(s->stop_requested.load()) { s->phase.store(0);s->busy.store(false); return 0; }
#ifdef MPC_MULTI_INPUT_STAGE3
        if(s->multirecord&&(s->requested_epoch!=s->epoch.load()||(s->parent&&s->parent->epoch.load()!=s->requested_epoch)))throw "Project changed before recording";
#endif
        s->start_epoch = s->epoch.load();
        void *things = FIELD(s->copy,0x78,void *);
        s->properties = FIELD(s->copy,0xc8,void *);
        s->program = things ? FIELD(things,0xb8,void *) : nullptr;
        s->pool = s->properties ? FIELD(s->properties,0x1278,void *) : nullptr;
        s->mode = rear_setting(0,REAR_MODE);
        s->targets[0] = rear_setting(0,REAR_TARGET); s->targets[1] = rear_setting(1,REAR_TARGET);
        bool legacy=true;
#ifdef MPC_MULTI_INPUT_STAGE3
        if(s->multirecord){legacy=false;s->destinations=sample_record_groups(&s->record_config,s->targets);if(!s->destinations)throw "Choose at least one valid input";s->mode=REAR_DUAL;s->start_source=s->source.load();}
#endif
        if (!s->program || !s->pool || !model(s) || !s->mode ||
            (legacy && s->mode == REAR_DUAL && s->targets[0] == s->targets[1])) throw "Choose two different destination pads";
        for (unsigned ch = 0; ch < 3; ++ch) {
            if (!selected_target(s,ch)) continue;
            void *instrument = native<void *(*)(void *,int)>(0x286bbe0)(s->program,(int)s->targets[ch]);
            if (!instrument || FIELD(instrument,0x2310,void *) != s->program) throw "Target pad not available";
            bool used = false;
            for (unsigned layer = 0; layer < 8; ++layer) {
                uintptr_t sample[2]{}; pad_source_layer_sample(instrument,(int)layer,sample,image+0x2803b90);
                s->before[ch][layer] = sample[0]; used = used || sample[0]; pad_assignment_release(image,sample);
            }
            if (used && !(s->overwrite & (1u << ch))) throw "Confirm replacement of occupied pads";
        }
        void *properties = s->properties_input;
#ifdef MPC_MULTI_INPUT_STAGE3
        if(s->multirecord){
            if(!properties||s->record_config.rate!=44100)throw "Input recorder is not ready";
            if(s->record_config.to_seq&&!s->record_config.to_arrange&&FIELD(things,0x1c8,uintptr_t)!=s->record_config.sequence)throw "Sequence changed before recording";
            for(const auto&row:s->record_config.row)if(row.enabled&&row.source!=0&&!source_input_external(s->start_source))throw "Choose Mic, Rear or USB";
            std::fprintf(stderr,
                "RECORD_TAP_START context=%u tap=%u source=%d inputs=%u%u%u rate=%u arrange=%u\n",
                s->context_id,s->record_config.tap,s->start_source,
                s->record_config.row[0].enabled,
                s->record_config.row[1].enabled,
                s->record_config.row[2].enabled,
                s->record_config.rate,s->record_config.to_arrange);
            if(!sample_record_begin("/data/TempProjects/Temp-Project_[ProjectData]",&s->record_config))throw "Cannot create recording files";
            message(s,1,"Waiting for input");s->phase.store(2,std::memory_order_release);if(s->cancel_requested.load()){if(s->parent)sample_record_stop();else sample_record_cancel();}else if(s->stop_requested.load())sample_record_stop();return 0;
        }
#endif
        if (!properties || s->source.load() != 1) throw "Select Rear as input source";
        /* Exact native FREE/SEQ length and threshold must be sampled before
         * arming. SEQ is enabled after transport-bound start is verified. */
        if (FIELD(properties,0xbb,unsigned char)&1) throw "Set Rec Length to Free for Rear recording";
        float db = FIELD(properties,0x44,float);
        float threshold = db <= -96.f ? 0.f : std::pow(10.f,db/20.f);
        unsigned mask = (s->mode == REAR_DUAL || s->mode == REAR_MIX) ? 3 : s->mode == REAR_LEFT ? 1 : 2;
        if (!rear_record_begin("/data/TempProjects/Temp-Project_[ProjectData]",mask,44100,threshold,0)) throw "Cannot create recording files";
        message(s,1,"Waiting for input / STOP to finish");
        s->phase.store(2,std::memory_order_release);
        if(s->stop_requested.load())rear_record_stop();
    } else if (command == 2) {
#ifdef MPC_MULTI_INPUT_STAGE3
        if(s->multirecord&&s->record_config.loop_count){
            /* Each sealed WAV gets its own free pad; the ring keeps capturing. */
            bool targets=model(s);s->destinations=s->loop_segment.count;
            for(unsigned g=0;targets&&g<s->destinations;++g){s->targets[g]=s->loop_segment.pads[g];void*instrument=native<void*(*)(void*,int)>(0x286bbe0)(s->program,(int)s->targets[g]);
                if(!instrument||FIELD(instrument,0x2310,void*)!=s->program){targets=false;break;}
                for(unsigned layer=0;layer<8;++layer){uintptr_t sample[2]{};pad_source_layer_sample(instrument,(int)layer,sample,image+0x2803b90);s->before[g][layer]=sample[0];if(sample[0])targets=false;pad_assignment_release(image,sample);}
            }
            bool applied=false;if(targets)try{applied=assign(s);}catch(...){}
            if(!applied){s->cancel_requested.store(1);sample_record_cancel();message(s,3,"Loop pad assignment failed; WAV files retained");sample_record_loop_ack();s->phase.store(2);return 0;}
            auto&info=s->take_info;info={};info.count=s->destinations;info.frames=s->loop_segment.frames;info.rate=s->record_config.rate;info.tap=s->record_config.tap;info.start=0;info.end=s->loop_segment.ticks;info.loop_pass=s->loop_segment.pass+1;
            for(unsigned g=0;g<info.count;++g){info.pads[g]=s->targets[g];for(const auto&r:s->record_config.row)if(r.enabled)info.sources[g]|=1u<<r.source;const char*path=s->loop_segment.paths[g];const char*asset=std::strstr(path,"RecordInputs-");std::snprintf(info.assets[g],128,"%s",asset?asset:path);}
            s->result_tick=0;sample_record_loop_ack();s->record_complete.store(1,std::memory_order_release);s->phase.store(2);message(s,2,"Loop pass saved; capture continues");return 0;
        }
#endif
#ifdef MPC_MULTI_INPUT_STAGE3
        record_memory_trace("assign-before",s->context_id,s->destinations);
#endif
        bool applied = false;
        try { applied = assign(s); } catch (...) {}
#ifdef MPC_MULTI_INPUT_STAGE3
        if(s->multirecord){
            if(applied){
                auto&info=s->take_info;info={};info.count=s->destinations;info.frames=sample_record_frames();info.rate=s->record_config.rate;info.tap=s->record_config.tap;info.start=sample_record_start_tick();info.end=sample_record_end_tick();
                std::fprintf(stderr,"MULTI_RECORD_AUDIO_CLOCK punch=%u start=%lld end=%lld frames=%llu\n",s->record_config.arrange_punch,(long long)info.start,(long long)info.end,(unsigned long long)info.frames);
                for(unsigned g=0;g<info.count;++g){info.pads[g]=s->targets[g];for(const auto&r:s->record_config.row)if(r.enabled&&r.pad==info.pads[g])info.sources[g]|=1u<<r.source;
                    const char*path=sample_record_file(g);const char*asset=std::strstr(path,"RecordInputs-");std::snprintf(info.assets[g],sizeof info.assets[g],"%s",asset?asset:path);}
                s->result_tick=sample_record_start_tick();s->record_complete.store(1,std::memory_order_release);message(s,2,"Recorded pads saved");}
            else{for(unsigned g=0;g<s->destinations;++g)std::fprintf(stderr,"MULTI_RECORD_RECOVERY %s\n",sample_record_file(g));message(s,3,"Cannot assign pads; WAV files retained");}
            record_memory_trace("assign-after",s->context_id,applied!=0);
            sample_record_release(1);
        }else
#endif
        if (applied) { rear_record_release(1); message(s,2,"Recorded inputs assigned"); }
        else { message(s,3,"Cannot assign inputs; recording files retained"); }
        s->phase.store(0);
        s->busy.store(false,std::memory_order_release);
    }
    return 0;
}
int guarded_tick(void *p) {
    auto *s = static_cast<Session *>(p);
    try { return owner_tick(p); }
    catch (const char *error) { message(s,3,error); }
    catch (...) { message(s,3,"Rear recording setup failed"); }
    s->phase.store(0);s->busy.store(false,std::memory_order_release);return 0;
}
#ifdef MPC_MULTI_INPUT_STAGE3
void sample_service_tick(Session*s,int source){
    if(s->phase.load(std::memory_order_acquire)==2){
        unsigned multi_state=sample_record_state();
        if(s->record_config.loop_count){
            if(source!=s->start_source||!model(s)||s->cancel_requested.load()){sample_record_cancel();if(multi_state==SAMPLE_RECORD_IDLE||multi_state==SAMPLE_RECORD_ERROR||multi_state==SAMPLE_RECORD_READY){sample_record_release(1);s->phase.store(0);s->busy.store(false);message(s,3,"Loop input/project changed; completed WAV files retained");}return;}
            if(!s->record_complete.load(std::memory_order_acquire)&&sample_record_loop_take(&s->loop_segment)){s->phase.store(3);s->command.store(2);if(!resample_queue_wake(s->queue)){s->command.store(0);s->phase.store(2);}return;}
            if(!s->record_complete.load()&&(multi_state==SAMPLE_RECORD_READY||multi_state==SAMPLE_RECORD_ERROR||multi_state==SAMPLE_RECORD_IDLE)){if(multi_state==SAMPLE_RECORD_ERROR)message(s,3,sample_record_error());else if(multi_state==SAMPLE_RECORD_READY)message(s,2,"Loop recording finished; playback continues");sample_record_release(1);s->phase.store(0);s->busy.store(false);}return;
        }
        if(source!=s->start_source||!model(s)||s->cancel_requested.load()||(s->record_config.to_seq&&!s->record_config.to_arrange&&FIELD(FIELD(s->copy,0x78,void*),0x1c8,uintptr_t)!=s->record_config.sequence)){
            if(s->parent)sample_record_stop();else sample_record_cancel();
            if(multi_state==SAMPLE_RECORD_READY||multi_state==SAMPLE_RECORD_ERROR||multi_state==SAMPLE_RECORD_IDLE){
                int keep=s->parent&&sample_record_frames();
                if(keep)for(unsigned g=0;g<s->destinations;++g)std::fprintf(stderr,"MULTI_RECORD_RECOVERY %s\n",sample_record_file(g));
                sample_record_release(keep);message(s,s->parent?(keep?3:0):3,s->parent?(keep?"Input/project changed; recorded WAV retained":"Waiting for next pad"):"Recording cancelled: input/project changed");s->phase.store(0);s->busy.store(false);
            }
        }
        else if(multi_state==SAMPLE_RECORD_READY){s->phase.store(3);s->command.store(2);if(!resample_queue_wake(s->queue)){s->command.store(0);s->phase.store(2);}}
        else if(multi_state==SAMPLE_RECORD_ERROR&&s->parent&&s->stop_requested.load()&&!sample_record_frames()){sample_record_release(0);message(s,0,"Waiting for next pad");s->busy.store(false);s->phase.store(0);}
        else if(multi_state==SAMPLE_RECORD_ERROR){message(s,3,sample_record_error());for(unsigned g=0;g<s->destinations;++g)std::fprintf(stderr,"MULTI_RECORD_RECOVERY %s\n",sample_record_file(g));sample_record_release(1);s->busy.store(false);s->phase.store(0);}
        else if(multi_state==SAMPLE_RECORD_IDLE){sample_record_release(0);message(s,s->parent?0:3,s->parent?"Waiting for next pad":"Recording cancelled");s->busy.store(false);s->phase.store(0);}
    }
}
void independent_tick(Session*s,int source){
 unsigned busy=0,receipts=0,n=s->groups.load(std::memory_order_acquire);
 for(unsigned g=0;g<n;++g){auto*child=s->children[g].load(std::memory_order_acquire);if(!child)continue;RecordContext scope(child->context_id);
  sample_service_tick(child,source);busy|=child->busy.load();receipts|=child->record_complete.load();}
 s->busy.store(busy!=0,std::memory_order_release);
 if(!busy&&!receipts&&s->finish_all.load()){s->groups.store(0);s->independent.store(0);s->multirecord=false;s->phase.store(0);}
}
#endif

}
extern "C" unsigned rear_ui_to_seq(void) __attribute__((weak));
extern "C" unsigned step_native_transport_playing(void) __attribute__((weak));
/* step_native.h has no C++ guards: reach the C symbol under another name, weak for the test harnesses. */
extern "C" int64_t am_step_clock_ticks(uint64_t *,unsigned *) __asm__("step_native_clock_ticks") __attribute__((weak));
namespace {
std::atomic<unsigned> mic_state_now{0}; std::atomic<int> mic_screen_visible{0};
/* To Seq: sequence position at the audio block where the take really starts (threshold crossed),
 * instead of where the UI later notices it. Native recorder (Mic/USB/Rear Stereo) and mod Rear recorder. */
std::atomic<float> hit_threshold{0.f};
std::atomic<int64_t> hit_tick{-1};
std::atomic<unsigned> hit_serial{0};
bool hit_native_done = false;
unsigned hit_last_rear_state = 0;
void note_hit() {
    if (!am_step_clock_ticks) return;
    uint64_t serial = 0; unsigned running = 0;
    int64_t t = am_step_clock_ticks(&serial,&running);
    if (!running || t < 0) return;
    hit_tick.store(t,std::memory_order_relaxed); hit_serial.fetch_add(1,std::memory_order_release);
}
}
extern "C" int rear_native_mic_waiting(void) { return mic_state_now.load() == 1; }
extern "C" int rear_native_take_hit(int64_t *tick) {
    static unsigned seen;
    unsigned n = hit_serial.load(std::memory_order_acquire);
    if (n == seen) return 0;
    seen = n; if (tick) *tick = hit_tick.load(std::memory_order_relaxed);
    return 1;
}
#ifdef MPC_MULTI_INPUT_STAGE3
static void clear_native_input(void*buffer){
    int channels=FIELD(buffer,0,int),frames=FIELD(buffer,4,int);auto**pcm=FIELD(buffer,0x10,float**);
    if(channels<1||channels>8||frames<1||frames>8192||!pcm)return;
    for(int ch=0;ch<channels;++ch)if(pcm[ch])std::memset(pcm[ch],0,(size_t)frames*sizeof(float));
    FIELD(buffer,0x128,unsigned char)|=1;
}
#endif
extern "C" void *rear_native_process(void *thread, void *position, void *buffer,rear_render_fn original) {
#ifdef MPC_PCM_CONTINUITY
    uint64_t entered=am_pcm_continuity_now(),native_ended=0;
    struct TailTiming {uint64_t&start;~TailTiming(){if(start)am_pcm_continuity_phase(2,start,am_pcm_continuity_now());}} tail_timing{native_ended};
    auto timed_original=[&](){uint64_t before=am_pcm_continuity_now();am_pcm_continuity_phase(0,entered,before);
        void*result=original(thread,position,buffer);native_ended=am_pcm_continuity_now();am_pcm_continuity_phase(1,before,native_ended);return result;};
#else
    auto timed_original=[&](){return original(thread,position,buffer);};
#endif

#ifdef MPC_RECORD_CHAIN_BYPASS
    return timed_original();
#endif
    int channels = FIELD(buffer,0,int), frames = FIELD(buffer,4,int);
    auto **pcm = FIELD(buffer,0x10,float **);
#ifdef MPC_MULTI_INPUT_STAGE1
    if(music_fx_mode_active()&&channels>=1&&channels<=8&&frames>0&&frames<=8192&&pcm&&pcm[0]&&(channels==1||pcm[1])){
        if(!source_monitor_begin((unsigned)frames)){
#ifdef MPC_MULTI_INPUT_STAGE3
            clear_native_input(buffer);
#endif
            return timed_original();
        }
        struct MonitorScope {~MonitorScope(){(void)source_monitor_end();}} scoped_monitor;
        /* Keep each physical source apart from Synth and from native recording.
         * The native monitor is suppressed by tick(); only the live Mixer master
         * consumes this scoped bus. Native recorder still receives one selected input. */
        static float synth[2][8192],physical[2][8192];
        const int selected_source=rear_native_source();
        const bool rear=input_active.load(std::memory_order_acquire)!=0;
        const float*pair[2]={nullptr,nullptr};
#ifdef MPC_MULTI_INPUT_STAGE2
        source_input_pair(selected_source,pcm,(unsigned)channels,&pair[0],&pair[1]);
#else
        (void)selected_source;pair[0]=pcm[0];pair[1]=channels>1?pcm[1]:nullptr;
#endif
        const bool silent=(FIELD(buffer,0x128,unsigned char)&1)!=0;
        for(unsigned ch=0;ch<2;++ch){
            if(silent||!pair[ch])std::memset(physical[ch],0,(size_t)frames*sizeof(float));
            else std::memcpy(physical[ch],pair[ch],(size_t)frames*sizeof(float));
            std::memset(synth[ch],0,(size_t)frames*sizeof(float));
        }
        if(am_synth_render_add)am_synth_render_add(synth[0],synth[1],(unsigned)frames);
#ifdef MPC_SAMPLE_LIVE_TUNER
        sample_live_tuner_push(TUNER_SYNTH_SOURCE,0,synth[0],synth[1],(unsigned)frames,44100);
#endif
        /* Mic Off in the instrument mutes only the microphone's live monitor
         * while Synth is active. Raw input remains available to an armed take;
         * Rear and USB are never muted by this synth preference. */
        source_monitor_external_monitor((!input_fx_mode||input_fx_mode()!=2)&&external_monitor_audible.load(std::memory_order_relaxed)&&source_input_monitor_allowed(selected_source,am_synth_mic_muted?am_synth_mic_muted():0));
        source_monitor_accumulate(SOURCE_SYNTH,synth[0],synth[1],(unsigned)frames,44100);
#ifdef MPC_MULTI_INPUT_STAGE2
        if(source_input_external(selected_source)){
            source_monitor_accumulate(SOURCE_REAR_STEREO,physical[0],physical[1],(unsigned)frames,44100);
        }
        if(rear){
#else
        if(rear){
            unsigned mode=rear_setting(0,REAR_MODE);
            if(mode==REAR_STEREO||mode==REAR_MIX)
                source_monitor_accumulate(SOURCE_REAR_STEREO,physical[0],physical[1],(unsigned)frames,44100);
            else{
                if(mode!=REAR_RIGHT)source_monitor_accumulate(SOURCE_REAR_L,physical[0],nullptr,(unsigned)frames,44100);
                if(mode!=REAR_LEFT)source_monitor_accumulate(SOURCE_REAR_R,physical[1],nullptr,(unsigned)frames,44100);
            }
#endif
            /* Existing Split recorder keeps L/R separate. A Synth note never
             * overwrites these physical samples or changes the selected ADC. */
            rear_audio_process_prepared(physical[0],physical[1],nullptr,nullptr,(unsigned)frames,44100,0,0);
        }
        if(input_fx_mode&&input_fx_mode()==2){
            std::memcpy(pcm[0],synth[0],(size_t)frames*sizeof(float));
            if(channels>1)std::memcpy(pcm[1],synth[1],(size_t)frames*sizeof(float));
            FIELD(buffer,0x128,unsigned char)=0;
        }
#ifdef MPC_MIXER_LIVE
        input_fx_audio(buffer,44100); /* legacy selected-input capture only */
#endif
        /* To Seq's legacy take-start observer remains active for one input. */
        bool seq=rear_ui_to_seq&&rear_ui_to_seq();
        unsigned armed=mic_state_now.load(std::memory_order_acquire);
        if(seq&&!(step_native_transport_playing&&step_native_transport_playing())&&
           (armed==1||(mic_screen_visible.load(std::memory_order_acquire)&&armed==0))){
            for(int ch=0;ch<channels;++ch)if(pcm[ch])std::memset(pcm[ch],0,(size_t)frames*sizeof(float));
            FIELD(buffer,0x128,unsigned char)=1;
        }
        if(armed!=1)hit_native_done=false;
        else if(seq&&!hit_native_done&&step_native_transport_playing&&step_native_transport_playing()){
            float threshold=hit_threshold.load(std::memory_order_relaxed);
            if(threshold<=0){hit_native_done=true;note_hit();}
            else if(!(FIELD(buffer,0x128,unsigned char)&1))for(int n=0;n<frames&&!hit_native_done;++n)
                if(std::fabs(pcm[0][n])>=threshold||std::fabs(pcm[1][n])>=threshold){hit_native_done=true;note_hit();}
        }
        unsigned rs=rear_record_state();if(seq&&rs==REAR_RECORDING&&hit_last_rear_state!=REAR_RECORDING)note_hit();hit_last_rear_state=rs;
#ifdef MPC_MULTI_INPUT_STAGE3
        /* Stage 3 records from retained source/track taps. Do not let the
         * stock monitor see another copy of the ADC (including unused pairs).
         * Native rendering still runs and writes its own output here. This
         * isolation does not depend on the asynchronous monitor property. */
        clear_native_input(buffer);
#endif
        void*result=timed_original();
        return result;
    }
#endif
    /* To Seq: the native Mic recorder is armed but the sequence is not playing yet. Keep the
     * recorder's threshold closed (silence in) until Play starts, then the take begins on signal. */
    if ((mic_state_now.load(std::memory_order_acquire) == 1 || (mic_screen_visible.load(std::memory_order_acquire) && mic_state_now.load(std::memory_order_acquire) == 0)) && rear_ui_to_seq && rear_ui_to_seq()
        && !(step_native_transport_playing && step_native_transport_playing()) && pcm && frames > 0 && frames <= 8192) {
        for (int ch = 0; ch < channels && ch < 8; ++ch) if (pcm[ch]) std::memset(pcm[ch],0,(size_t)frames*sizeof(float));
    }
    static float synth_keep[2][8192]; int synth_direct = 0;
    /* Input routing: 2 = Input track with the synth as its input. The synth replaces the audio source (Mic param On layers it). */
    unsigned in_mode = input_fx_mode ? input_fx_mode() : 1u;
    bool synth_replace = in_mode == 2 && !(am_synth_param_get && am_synth_param_get(8));
    if (synth_replace && pcm && frames > 0 && frames <= 8192)
        for (int ch = 0; ch < channels && ch < 8; ++ch) if (pcm[ch]) std::memset(pcm[ch],0,(size_t)frames*sizeof(float));
    if (in_mode == 2 && am_synth_render_add && pcm && frames > 0 && frames <= 8192 && channels >= 1 && pcm[0])
    {
        static float synth_out[2][8192];
        std::memset(synth_out,0,sizeof synth_out);
        am_synth_render_add(synth_out[0], synth_out[1], (unsigned)frames);
        for (int n = 0; n < frames; ++n) { pcm[0][n] += synth_out[0][n]; if (channels >= 2 && pcm[1]) pcm[1][n] += synth_out[1][n]; }
        FIELD(buffer,0x128,unsigned char) &= (unsigned char)~1u; /* no longer a silent buffer */
        synth_direct = frames;
    }
    bool prepared_mix=input_active.load(std::memory_order_acquire)&&rear_setting(0,REAR_MODE)==REAR_MIX&&
        channels>=2&&frames>0&&frames<=8192&&pcm&&pcm[0]&&pcm[1];
    if(prepared_mix){
        if(FIELD(buffer,0x128,unsigned char)&1)std::memset(mixed_input,0,sizeof mixed_input);
        else rear_mix_prepare(pcm[0],pcm[1],mixed_input[0],mixed_input[1],(unsigned)frames,44100);
        std::memcpy(pcm[0],mixed_input[0],(size_t)frames*sizeof(float));std::memcpy(pcm[1],mixed_input[1],(size_t)frames*sizeof(float));
    }
#ifdef MPC_MIXER_LIVE
    /* Mic/USB/Rear share this input callback. Rear Mix pan/level precede FX;
     * native monitoring/recording and custom Rear recording receive its result. */
    input_fx_audio(buffer,44100);
#endif
    if (synth_direct > 0 && pcm && channels >= 2 && pcm[0] && pcm[1]) { /* keep the processed (Input level + FX) signal for the direct output */
        std::memcpy(synth_keep[0], pcm[0], (size_t)synth_direct*sizeof(float)); std::memcpy(synth_keep[1], pcm[1], (size_t)synth_direct*sizeof(float));
    }
    bool capture = input_active.load(std::memory_order_acquire) && channels >= 2 && frames > 0 && frames <= 8192 && pcm && pcm[0] && pcm[1];
    if (capture) {
        if (FIELD(buffer,0x128,unsigned char)&1) std::memset(raw,0,sizeof(raw));
        else { std::memcpy(raw[0],pcm[0],(size_t)frames*sizeof(float)); std::memcpy(raw[1],pcm[1],(size_t)frames*sizeof(float)); }
        /* Rear is heard through the native monitor, like Mic: the native monitor feeds the engine
         * output, which the Mixer takes into Master (meters, compressor, main out, headphones).
         * Monitoring added after original() reached only the headphones. So the Rear mix
         * (Level / Pan / Mon L/R per jack) is built here, before original(); the mod's own Rear
         * recorder keeps the copy in raw (dry for L, R and Split; prepared for L+R Mix). */
        std::memset(monitoring[0],0,(size_t)frames*sizeof(float));
        std::memset(monitoring[1],0,(size_t)frames*sizeof(float));
        bool own = rear_setting(0,REAR_ENABLED) != 0;
        rear_audio_process_prepared(raw[0],raw[1],monitoring[0],monitoring[1],(unsigned)frames,44100,own,prepared_mix);
        bool silent = true;
        if (own) for (int ch = 0; ch < 2; ++ch) {
            std::memcpy(pcm[ch],monitoring[ch],(size_t)frames*sizeof(float));
            for (int n = 0; n < frames && silent; ++n) silent = monitoring[ch][n] == 0.f;
        }
        if (own) {
            for (int ch = 2; ch < channels && ch < 8 && silent; ++ch)
                if (pcm[ch]) for (int n = 0; n < frames && silent; ++n) silent = pcm[ch][n] == 0.f;
            FIELD(buffer,0x128,unsigned char) = silent ? 1 : 0;
        }
    }
    {   /* To Seq start position (see note_hit). Only on the first crossing of an armed take. */
        bool seq = rear_ui_to_seq && rear_ui_to_seq();
        unsigned armed = mic_state_now.load(std::memory_order_acquire);
        if (armed != 1) hit_native_done = false;
        else if (seq && !hit_native_done && pcm && channels >= 1 && frames > 0 && frames <= 8192 &&
                 step_native_transport_playing && step_native_transport_playing()) {
            float thr = hit_threshold.load(std::memory_order_relaxed);
            bool silent_block = FIELD(buffer,0x128,unsigned char) & 1;
            if (thr <= 0.f) { hit_native_done = true; note_hit(); }   /* no threshold: the take starts with Play */
            else if (!silent_block)
                for (int n = 0; n < frames && !hit_native_done; ++n)
                    for (int ch = 0; ch < channels && ch < 2; ++ch)
                        if (pcm[ch] && std::fabs(pcm[ch][n]) >= thr) { hit_native_done = true; note_hit(); break; }
        }
        unsigned rs = rear_record_state();
        if (seq && rs == REAR_RECORDING && hit_last_rear_state != REAR_RECORDING) note_hit();
        hit_last_rear_state = rs;
    }
    void *result=timed_original();
    if (synth_direct > 0 && !monitor_active.load(std::memory_order_acquire) && (!am_synth_direct_out || am_synth_direct_out())) {
        /* Synth is heard even when the input is not monitored: add it to the output buffer like the monitor path does. */
        float **op = FIELD(buffer,0x10,float **);
        if (op && FIELD(buffer,0,int) >= 2 && op[0] && op[1]) {
            float target = synth_main_gain.load(std::memory_order_relaxed);
            for (int n = 0; n < synth_direct; ++n) {
                synth_current_gain += (target - synth_current_gain) * .004525f;
                float g = synth_current_gain;
                op[0][n] += synth_keep[0][n] * g; op[1][n] += synth_keep[1][n] * g;
            }
            FIELD(buffer,0x128,unsigned char) = 0;
        }
    }
    return result;
}

extern "C" void step_native_find_controller(void *) __attribute__((weak));
extern "C" void am_record_state_stub(void);
extern "C" uintptr_t am_record_state_resume;
namespace {
std::atomic<unsigned> mic_state{0}, mic_events{0}, mic_pad{0};
bool install_record_hook() {
    // SampleRecordModeScreen state handler: first six instructions are position independent.
    constexpr uint32_t expected[] = {0xd503233f,0xa9bc7bfd,0x910003fd,0xa90153f3,0xaa0003f4,0xf94dfc13};
    auto *entry = reinterpret_cast<unsigned char *>(image + 0x167b550);
    if (std::memcmp(entry,expected,sizeof(expected)) != 0) return false;
    auto *page = reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(entry) & ~uintptr_t(4095));
    if (mprotect(page,4096,PROT_READ|PROT_WRITE) != 0) return false;
    constexpr uint32_t jump[] = {0xd503245f,0x58000070,0xd61f0200,0xd503201f};
    const auto callback = reinterpret_cast<uintptr_t>(am_record_state_stub);
    am_record_state_resume = reinterpret_cast<uintptr_t>(entry) + 24;
    std::memcpy(entry,jump,sizeof(jump));
    std::memcpy(entry+sizeof(jump),&callback,sizeof(callback));
    __builtin___clear_cache(reinterpret_cast<char *>(entry),reinterpret_cast<char *>(entry+24));
    if (mprotect(page,4096,PROT_READ|PROT_EXEC) != 0) _exit(122);
    return true;
}
}
extern "C" void am_record_state_seen(void *screen,int state) {
    unsigned pad = 0xffffu;
    if (screen) {
        void *a = FIELD(screen,288,void *);
        void *b = a ? FIELD(a,96,void *) : nullptr;
        if (b) pad = static_cast<unsigned>(FIELD(b,8552,int));
    }
    {float db=-999.f;auto*ss=session.load();if(ss&&ss->properties_input)db=FIELD(ss->properties_input,0x44,float);
     std::fprintf(stderr,"MIC_STATE state=%d pad=%u threshold=%.1f playing=%u\n",state,pad,(double)db,step_native_transport_playing?step_native_transport_playing():0u);}
#ifdef MPC_RECORD_DIAGNOSTICS
    auto*s=session.load();unsigned target=s&&s->recorder?FIELD(s->recorder,0x118,unsigned):128;
    unsigned prev=probe_state.exchange((unsigned)state);
    if(state==3&&prev!=3){probe_pad.store(target);probe_id.fetch_add(1);}
    std::fprintf(stderr,"MIC_TAKE id=%u state=%d recorder_pad=%u selected_pad=%u chain=%s\n",probe_id.load(),state,target,pad,
#ifdef MPC_RECORD_CHAIN_BYPASS
      "dry"
#else
      "normal"
#endif
    );
#endif
    if (state == 1 || state == 3) {
        auto *sess = session.load();
        void *objs[3] = {sess ? sess->recorder : nullptr, sess ? sess->properties_input : nullptr, nullptr};
        if (screen) { void *a = FIELD(screen,288,void *); objs[2] = a ? FIELD(a,96,void *) : nullptr; }
        static const char *names[3] = {"rec","prop","sel"};
        for (int k = 0; k < 3; ++k) if (objs[k]) {
            char line[700]; int n = std::snprintf(line,sizeof line,"MIC_DUMP s=%d %s:",state,names[k]);
            unsigned lim = k==2 ? 0x2400 : 0x400;
            for (unsigned off = k==2 ? 0x2000 : 0; off < lim && n < 650; off += 4) {
                int v = FIELD(objs[k],off,int);
                if (v >= 0 && v <= 63 && v != 0) n += std::snprintf(line+n,sizeof line-n," %x=%d",off,v);
            }
            std::fprintf(stderr,"%s\n",line);
        }
    }
    mic_pad.store(pad); mic_state.store(static_cast<unsigned>(state));
    mic_state_now.store(static_cast<unsigned>(state),std::memory_order_release);
    // Observed on device: 0 idle, 1 armed/waiting for signal, 3 recording.
    static int previous = 0;
    if (state == 3 && previous != 3) { if (step_native_find_controller) step_native_find_controller(screen); mic_events.fetch_add(1); }
    previous = state;
}
extern "C" int rear_native_mic_event(unsigned *pad) {
    static unsigned seen;
    unsigned n = mic_events.load();
    if (n == seen) return 0;
    seen = n; if (pad) *pad = mic_pad.load();
    return 1;
}
extern "C" int rear_native_arrange_context(uintptr_t*base,void**context,void**services,uintptr_t*program,uint64_t*epoch,uint64_t reserved[2]){
 auto*s=session.load();if(!s||!s->live.load()||!base||!context||!services||!program||!epoch||!reserved)return 0;void*things=FIELD(s->copy,0x78,void*);void*p=things?FIELD(things,0xb8,void*):nullptr;if(!p)return 0;
 *base=image;*context=s->copy;*services=s->services;*program=(uintptr_t)p;*epoch=s->epoch.load();reserved[0]=reserved[1]=0;
#ifdef MPC_MULTI_INPUT_STAGE3
 if(s->busy.load()&&s->multirecord)for(const auto&r:s->record_config.row)if(r.enabled&&r.pad<128)reserved[r.pad/64]|=UINT64_C(1)<<(r.pad%64);
#endif
 return 1;
}
extern "C" uintptr_t rear_native_arrange_sample(unsigned pad,uint64_t*frames){
 auto*s=session.load();if(!s||!s->live.load()||pad>=128||!frames)return 0;void*things=FIELD(s->copy,0x78,void*);void*p=things?FIELD(things,0xb8,void*):nullptr;if(!p)return 0;void*instrument=native<void*(*)(void*,int)>(0x286bbe0)(p,(int)pad);if(!instrument)return 0;uintptr_t sample[2]{};pad_source_layer_sample(instrument,0,sample,image+0x2803b90);uintptr_t result=0;
 if(sample[0]&&FIELD((void*)sample[0],0x130,void*)&&native<int(*)(void*)>(0x2941f90)((void*)sample[0])==44100&&native<int(*)(void*)>(0x2941f70)((void*)sample[0])==2){int n=native<int(*)(void*)>(0x2941f80)((void*)sample[0]);if(n>0){*frames=(uint64_t)n;result=sample[0];}}pad_assignment_release(image,sample);return result;
}
extern "C" int rear_native_install(uintptr_t base) {
    image = base;
    auto *instruction = reinterpret_cast<uint32_t *>(base+0x14e9cfc);
    constexpr uint32_t expected = 0x94000000u | ((0x18d7630u-0x14e9cfcu)/4);
    if (*instruction != expected || sysconf(_SC_PAGESIZE) != 4096) return 0;
    if (!install_monitor_feedback()) return 0;
    if (!install_record_hook()) std::fprintf(stderr,"MIC_HOOK not installed\n");
    return 1;
}
extern "C" void rear_native_bind(void *copy, void *services) {
    auto *s = new(std::nothrow)Session{}; if (!s) return;
    s->copy = copy; s->services = services;
    s->queue = resample_queue_create(image,copy,guarded_tick,s);
    session.store(s,std::memory_order_release);
}
extern "C" void rear_native_dead(void *copy) {
    auto *s = session.load(); if (!s || s->copy != copy) return;
    rear_pad_freeze_context_dead(copy);
    rear_arrange_export_context_dead(copy);
    rear_freeze_resources_context_dead(copy);
    s->live.store(false); s->epoch.fetch_add(1); resample_queue_stop(s->queue);
    rear_record_cancel(); input_active.store(0); monitor_active.store(0);
#ifdef MPC_MULTI_INPUT_STAGE3
    sample_record_cancel();
    if(s)s->finish_all.store(1);
    if(s)for(unsigned g=0;g<s->groups.load();++g){auto*child=s->children[g].load();if(child){child->cancel_requested.store(1);RecordContext scope(child->context_id);sample_record_stop();}}
#endif
}
extern "C" void rear_native_project_changed() {
#ifdef MPC_MULTI_INPUT_STAGE1
    source_channel_reset();
#endif
    auto *s = session.load(); if (s){rear_freeze_resources_context_dead(s->copy);s->epoch.fetch_add(1);}
    rear_record_cancel();
#ifdef MPC_MULTI_INPUT_STAGE3
    sample_record_cancel();
    if(s)s->finish_all.store(1);
    if(s)for(unsigned g=0;g<s->groups.load();++g){auto*child=s->children[g].load();if(child){child->cancel_requested.store(1);RecordContext scope(child->context_id);sample_record_stop();}}
#endif
}
extern "C" int rear_mic_screen_visible(void) { return mic_screen_visible.load(std::memory_order_acquire)
#ifdef MPC_MULTI_INPUT_STAGE3
    ||sample_record_ui_arranging()
#endif
    ; }
extern "C" void rear_native_tick(int visible) {
#ifdef MPC_MULTI_INPUT_STAGE1
    {static unsigned last_missed,success_logged,lines;unsigned diag[3];source_monitor_diagnostics(diag);
     if(lines<20&&((diag[1]&&!success_logged)||diag[2]!=last_missed)){
        std::fprintf(stderr,"SOURCE_MONITOR blocks=%u consumed=%u missed=%u\n",diag[0],diag[1],diag[2]);
        last_missed=diag[2];success_logged=diag[1]!=0;++lines;
     }}
#endif
    mic_screen_visible.store(visible?1:0,std::memory_order_release);
    if (!visible) mic_state_now.store(0,std::memory_order_release); /* never keep the input gated off the record screen */
    auto *s = session.load(); if (!s || !s->live.load()) return;
#ifdef MPC_RECORD_DIAGNOSTICS
    {static unsigned tick;unsigned expected=0;if(probe_id.load()&&++tick%20==0&&!s->busy.load()&&s->command.compare_exchange_strong(expected,3))if(!resample_queue_wake(s->queue))s->command.store(0);}
#endif
    if(!s->looked_up){
        s->looked_up=true;
        auto *engine=lookup(s->services,image+0x6e0c988);
        s->properties_input=engine&&FIELD(engine,0,uintptr_t)==image+0x6e0cf38?FIELD(engine,0x5e0,void *):nullptr;
        s->recorder=find_recorder(s->copy);
        if(!s->properties_input&&s->recorder&&FIELD(s->recorder,0,uintptr_t)==image+0x6d8de80)s->properties_input=FIELD(s->recorder,0xc0,void *);
        s->loader=lookup(s->services,image+0x6e08dd0);
        std::fprintf(stderr,"REAR_BIND properties=%u recorder=%u loader=%u queue=%u props_addr=%p image=%p\n",s->properties_input!=nullptr,s->recorder!=nullptr,s->loader!=nullptr,s->queue!=nullptr,s->properties_input,(void*)image);
        if(FILE*f=std::fopen("/tmp/am_props.txt","w")){std::fprintf(f,"props=%p image=%p\n",s->properties_input,(void*)image);std::fclose(f);}
    }
    if(!s->recorder&&visible)s->recorder=find_recorder(s->copy);
    void *properties = s->properties_input;
    if (!properties) return;
    int source = FIELD(properties,0x24,int), monitor = FIELD(properties,0x98,int);
    s->source.store(source); s->monitor.store(monitor);
    bool audible=external_monitor_allowed(monitor,visible);
    external_monitor_audible.store(audible,std::memory_order_relaxed);
    {float db = FIELD(properties,0x44,float);
     hit_threshold.store(!std::isfinite(db) || db <= -96.f ? 0.f : std::pow(10.f,db/20.f),std::memory_order_relaxed);}
    bool rear = source == 1;
    bool enabled = rear_setting(0,REAR_ENABLED) != 0;
    bool available = s->recorder && FIELD(s->recorder,0,uintptr_t) == image+0x6d8de80;
    void *recorder=available?FIELD(s->recorder,0x88,void *):nullptr;
    bool have_monitor=recorder&&FIELD(recorder,0,uintptr_t)==image+0x6da3008;
    /* Rear always runs through the mod's Rear mix (Level / Pan / Mon L/R), which is then heard
     * through the native monitor; switch it on here so no screen has to do it first. */
    if (rear && !enabled && rear_set_setting(0,REAR_ENABLED,1)) enabled = true;
    if (have_monitor) {
        /* The native monitor is no longer replaced for Rear; this only restores it once
         * after an older session state had suppressed it. */
        bool suppress = false;
#ifdef MPC_MULTI_INPUT_STAGE1
        suppress=music_fx_mode_active()&&(
#ifdef MPC_MULTI_INPUT_STAGE2
            source_input_external(source)||
#else
            rear||
#endif
            (input_fx_mode&&input_fx_mode()==2));
#endif
        if (suppress || s->monitor_suppressed) {
            void *previous = monitor_feedback_blocked;
            monitor_feedback_blocked = properties;
            native<void(*)(void *,int)>(0x13904f0)(static_cast<char *>(recorder)+0x190,
                !suppress && audible);
            monitor_feedback_blocked = previous;
        }
        s->monitor_suppressed = suppress;
    }
    input_active.store(rear,std::memory_order_release);
    bool custom_monitor = false; /* Rear monitoring is native now (see rear_native_process) */
    {float gm = workflow_main_output_gain(); synth_main_gain.store(gm < 0.f ? 1.f : gm, std::memory_order_relaxed);}
    monitor_active.store(custom_monitor,std::memory_order_release);
    {static int last_log=-1;int key=(source&7)|((monitor&3)<<3)|(enabled?32:0)|(custom_monitor?64:0)|(have_monitor?128:0)|(visible?256:0)|(s->monitor_suppressed?512:0)|(audible?1024:0);
     if(key!=last_log){last_log=key;std::fprintf(stderr,"REAR_MONITOR source=%d monitor=%d enabled=%d have_native_monitor=%d visible=%d custom=%d suppress_native=%d\n",source,monitor,enabled?1:0,have_monitor?1:0,visible?1:0,custom_monitor?1:0,s->monitor_suppressed?1:0);}}
    unsigned state = rear_record_state();
#ifdef MPC_MULTI_INPUT_STAGE3
    if(s->independent.load(std::memory_order_acquire)){independent_tick(s,source);}
    else if(s->multirecord){sample_service_tick(s,source);}
    else
#endif
    if (s->phase.load(std::memory_order_acquire)==2) {
        if ((source != 1 || !model(s)) && state >= REAR_PREPARING && state <= REAR_FINISHING) rear_record_cancel();
        if (state == REAR_READY) {
            s->phase.store(3);s->command.store(2);
            if (!resample_queue_wake(s->queue)) { s->command.store(0);s->phase.store(2); }
        } else if (state == REAR_ERROR) { message(s,3,rear_record_error()); s->busy.store(false);s->phase.store(0); }
        else if (state == REAR_IDLE) { rear_record_release(0); message(s,3,"Recording cancelled"); s->busy.store(false);s->phase.store(0); }
    }
    unsigned occupied = 0;
    void *things = FIELD(s->copy,0x78,void *); void *program = things ? FIELD(things,0xb8,void *) : nullptr;
    if (program) for (unsigned ch = 0; ch < 2; ++ch) {
        void *instrument = native<void *(*)(void *,int)>(0x286bbe0)(program,(int)rear_setting(ch,REAR_TARGET));
        if (instrument && native<int(*)(void *)>(0x2804760)(instrument)) occupied |= 1u << ch;
    }
    s->occupied.store(occupied);
}
extern "C" int rear_native_start(unsigned overwrite) {
    auto *s = session.load();
    if (!s || !s->live.load() || !s->loader || !s->properties_input || !s->queue || s->busy.exchange(true)) return 0;
    if (rear_record_state() != REAR_IDLE) { s->busy.store(false); return 0; }
#ifdef MPC_MULTI_INPUT_STAGE3
    s->multirecord=false;
#endif
    s->overwrite = overwrite; s->stop_requested.store(0);s->phase.store(1);s->command.store(1);
    if (resample_queue_wake(s->queue)) return 1;
    s->command.store(0); s->phase.store(0);s->busy.store(false); return 0;
}
extern "C" int rear_native_busy() { auto *s = session.load(); return s && s->busy.load(); }
extern "C" int rear_native_source() { auto *s = session.load(); return s ? s->source.load() : -1; }
extern "C" int rear_native_threshold(float *db) { auto *s = session.load(); if(!s||!s->properties_input||!db) return 0; float v = FIELD(s->properties_input,0x44,float); if(!std::isfinite(v)||v<-120.f||v>6.f) return 0; *db=v; return 1; }
/* Stock Input Config setters, found with hardware watchpoints in the lab: Property<int>::set(obj=props+0x8, source)
 * 1563370 and Property<float>::set(obj=props+0x28, dB) 13bbb20; both notify the stock UI/observers. Fail closed. */
extern "C" int rear_native_source_set(int v) {
    auto *s=session.load();
    if(!s||!s->live.load()||!s->properties_input||s->busy.load()||(v!=0&&v!=1&&v!=4&&v!=5&&v!=6&&v!=7))return 0;
    if(FIELD((void*)(image+0x1563370),0,uint32_t)!=0xd503233fu)return 0;
    int cur=FIELD(s->properties_input,0x24,int);if(cur<0||cur>7)return 0;
    if(cur!=v)native<void(*)(void *,int)>(0x1563370)(static_cast<char *>(s->properties_input)+0x8,v);
    return 1;
}
/* Synth as the Input source: it is mixed into the Input stream, which the recorder only reads on Mic, Rear or USB.
 * One action for every way of choosing it (K1, Mixer ROUTE, 16 Levels keyboard): off Resample, then Synth mode.
 * Returns 0 while a recording holds the source. */
extern "C" int rear_native_use_synth(void) {
    if(rear_native_busy())return 0;
    int cur = rear_native_source();
    if (cur != 0 && cur != 1 && cur != 5 && cur != 6 && cur != 7 && !rear_native_source_set(0)) return 0;
    if (input_fx_set_mode) input_fx_set_mode(2);
    return 1;
}
extern "C" int rear_native_threshold_set(float db) {
    auto *s=session.load();
    if(!s||!s->live.load()||!s->properties_input||!std::isfinite(db))return 0;
    db=db==-96.f?-96.f:std::fmin(0.f,std::fmax(-60.f,db));
    if(FIELD((void*)(image+0x13bbb20),0,uint32_t)!=0xd503233fu)return 0;
    float cur=FIELD(s->properties_input,0x44,float);if(!std::isfinite(cur)||cur<-120.f||cur>6.f)return 0;
    if(cur!=db)native<void(*)(void *,float)>(0x13bbb20)(static_cast<char *>(s->properties_input)+0x28,db);
    return 1;
}
/* Raw stock Threshold (may be very low / -inf = no threshold) and exact restore of a saved value. */
/* Project's current sequence pointer (things+0x1c8, the field the Step controller reads), compared only. */
extern "C" uintptr_t rear_native_current_sequence(void) {
    auto *s=session.load(); if(!s||!s->live.load()) return 0;
    void *things=FIELD(s->copy,0x78,void *);
    return things ? FIELD(things,0x1c8,uintptr_t) : 0;
}
extern "C" int rear_native_threshold_raw(float *db) {
    auto *s=session.load(); if(!s||!s->live.load()||!s->properties_input||!db) return 0;
    *db=FIELD(s->properties_input,0x44,float); return 1;
}
extern "C" int rear_native_threshold_restore(float db) {
    auto *s=session.load();
    if(!s||!s->live.load()||!s->properties_input||std::isnan(db)||db>6.f)return 0;
    if(FIELD((void*)(image+0x13bbb20),0,uint32_t)!=0xd503233fu)return 0;
    if(FIELD(s->properties_input,0x44,float)!=db)native<void(*)(void *,float)>(0x13bbb20)(static_cast<char *>(s->properties_input)+0x28,db);
    return 1;
}
extern "C" int rear_native_monitor() { auto *s = session.load(); return s&&s->live.load()&&s->properties_input ? s->monitor.load() : -1; }
extern "C" int rear_native_monitor_set(unsigned value) {
    auto *s=session.load();
    if(!s||!s->live.load()||!s->properties_input||value>2)return 0;
    native<void(*)(void *,unsigned)>(0x15636c0)(static_cast<char *>(s->properties_input)+0x48,value);
    s->monitor.store((int)value);
    return 1;
}
extern "C" void rear_native_monitor_on() {
    auto *s=session.load();
    if(s&&s->live.load()&&s->properties_input)rear_native_monitor_set(2);
}
extern "C" void rear_native_stop() {
    auto *s=session.load();if(s)s->stop_requested.store(1);
#ifdef MPC_MULTI_INPUT_STAGE3
    if(s&&s->independent.load()){
        s->finish_all.store(1);
        for(unsigned g=0;g<s->groups.load();++g)sample_record_native_stop_group(g);
        return;
    }
    if(s&&s->multirecord){sample_record_stop();return;}
#endif
    rear_record_stop();
}
#ifdef MPC_MULTI_INPUT_STAGE3
extern "C" int sample_record_native_start_independent(const sample_record_config*config,unsigned overwrite){
 auto*s=session.load();unsigned pads[3];unsigned count=sample_record_groups(config,pads);
 if(!s||!count||config->to_arrange||!s->live.load()||!s->loader||!s->properties_input||!s->queue||s->independent.load()||s->busy.exchange(true))return 0;
 if(rear_record_state()!=REAR_IDLE||sample_record_state()!=SAMPLE_RECORD_IDLE){s->busy.store(false);return 0;}
 for(unsigned g=0;g<count;++g){RecordContext scope(g+1);if(sample_record_state()!=SAMPLE_RECORD_IDLE){s->busy.store(false);return 0;}}
 Session*children[3]{};
 for(unsigned g=0;g<count;++g){auto*child=new(std::nothrow)Session{};if(!child){for(auto*c:children)delete c;s->busy.store(false);return 0;}children[g]=child;
  child->parent=s;child->copy=s->copy;child->services=s->services;child->properties_input=s->properties_input;child->loader=s->loader;child->queue=s->queue;child->looked_up=true;
  child->context_id=g+1;child->source.store(s->source.load());child->epoch.store(s->epoch.load());child->requested_epoch=s->epoch.load();child->record_config=*config;child->multirecord=true;
  for(unsigned i=0;i<3;++i){child->record_config.row[i].enabled=config->row[i].enabled&&config->row[i].pad==pads[g];if(child->record_config.row[i].enabled)child->source_rows|=1u<<i;}
  if(!child->record_config.row[0].enabled){child->record_config.synth_id=0;child->record_config.synth_epoch=0;}
  child->target_pad.store(pads[g]);child->overwrite=(overwrite>>g)&1u;child->busy.store(true);child->phase.store(1);child->command.store(1);
 }
 s->record_config=*config;s->record_complete.store(0);message(s,0,"");s->multirecord=true;s->finish_all.store(0);s->stop_requested.store(0);
 for(unsigned g=0;g<count;++g)s->children[g].store(children[g],std::memory_order_release);
 s->groups.store(count,std::memory_order_release);s->independent.store(1,std::memory_order_release);
 if(resample_queue_wake(s->queue))return 1;
 s->independent.store(0);s->groups.store(0);s->busy.store(false);for(auto*c:children)delete c;for(auto&c:s->children)c.store(nullptr);return 0;
}
extern "C" unsigned sample_record_native_group_count(){auto*s=session.load();return s&&s->independent.load()?s->groups.load():0;}
static Session*sample_child(unsigned g){auto*s=session.load();return s&&s->independent.load()&&g<s->groups.load()?s->children[g].load():nullptr;}
extern "C" unsigned sample_record_native_group_pad(unsigned g){auto*c=sample_child(g);return c?c->target_pad.load():128;}
extern "C" unsigned sample_record_native_group_rows(unsigned g){auto*c=sample_child(g);return c?c->source_rows:0;}
extern "C" unsigned sample_record_native_group_state(unsigned g){auto*c=sample_child(g);if(!c)return SAMPLE_RECORD_IDLE;RecordContext scope(c->context_id);return c->busy.load()&&c->phase.load()==1?(unsigned)SAMPLE_RECORD_PREPARING:sample_record_state();}
extern "C" int sample_record_native_stop_group(unsigned g){auto*c=sample_child(g);if(!c||!c->busy.load())return 0;c->stop_requested.store(1);RecordContext scope(c->context_id);
 /* Stop drains any in-flight first audio block; Cancel could discard that block. */
 sample_record_stop();return 1;}
extern "C" int sample_record_native_resume_group(unsigned g,unsigned pad,float threshold){
 auto*s=session.load();auto*c=sample_child(g);if(!s||!c||pad>=128||!std::isfinite(threshold)||threshold<0||threshold>1||s->finish_all.load()||c->busy.load()||c->record_complete.load()||c->command.load())return 0;
 for(unsigned k=0;k<s->groups.load();++k)if(k!=g){auto*other=sample_child(k);if(other&&other->busy.load()&&other->target_pad.load()==pad)return 0;}
 if(rear_native_bank_occupied(pad/16)&(1u<<(pad%16)))return 0;
 {RecordContext scope(c->context_id);if(sample_record_state()!=SAMPLE_RECORD_IDLE)return 0;}
 if(s->epoch.load()!=c->requested_epoch)return 0;
 for(unsigned i=0;i<3;++i)if(c->source_rows&(1u<<i)){c->record_config.row[i].pad=pad;s->record_config.row[i].pad=pad;}
 message(s,0,"");c->source.store(s->source.load());c->record_config.threshold=threshold;c->target_pad.store(pad);c->overwrite=0;c->cancel_requested.store(0);c->stop_requested.store(0);c->busy.store(true);c->phase.store(1);c->command.store(1);s->busy.store(true);
 std::fprintf(stderr,
     "RECORD_TAP_RESUME group=%u pad=%u tap=%u\n",
     g,pad,c->record_config.tap);
 if(resample_queue_wake(s->queue))return 1;
 c->command.store(0);c->phase.store(0);c->busy.store(false);return 0;
}
extern "C" unsigned sample_record_native_state(){
 auto*s=session.load();if(!s)return sample_record_state();
 /* Arm is accepted before the owner queue allocates the ring/starts the WAV
  * worker. Publish that interval as PREPARING, never as raw recorder IDLE. */
 if(!s->independent.load())return s->busy.load(std::memory_order_acquire)&&s->multirecord&&s->phase.load(std::memory_order_acquire)==1?(unsigned)SAMPLE_RECORD_PREPARING:sample_record_state();
 unsigned state=SAMPLE_RECORD_IDLE;
 for(unsigned g=0;g<s->groups.load();++g){unsigned v=sample_record_native_group_state(g);if(v==SAMPLE_RECORD_RUNNING)return v;if(v==SAMPLE_RECORD_WAITING)state=v;else if(v!=SAMPLE_RECORD_IDLE&&state!=SAMPLE_RECORD_WAITING)state=v;}return state;
}
extern "C" uint64_t sample_record_native_frames(){auto*s=session.load();if(!s||!s->independent.load())return sample_record_frames();uint64_t frames=0;for(unsigned g=0;g<s->groups.load();++g){auto*c=sample_child(g);if(c&&c->busy.load()){RecordContext scope(c->context_id);frames=std::max(frames,sample_record_frames());}}return frames;}
extern "C" int sample_record_native_start(const sample_record_config*config,unsigned overwrite){
    unsigned pads[3];unsigned count=sample_record_groups(config,pads);if(!count)return 0;
    std::fprintf(stderr,"MULTI_RECORD_PLAN tap=%u inputs=%u%u%u files=%u to_seq=%u\n",config->tap,config->row[0].enabled,config->row[1].enabled,config->row[2].enabled,count,config->to_seq);
    for(unsigned i=0;i<3;++i)std::fprintf(stderr,"MULTI_RECORD_ROW row=%u on=%u source=%u output=%u pad=%u\n",i,config->row[i].enabled,config->row[i].source,config->row[i].output,config->row[i].pad);
    auto*s=session.load();if(!s||!s->live.load()||!s->loader||!s->properties_input||!s->queue||s->busy.exchange(true))return 0;
    if(s->independent.load()||rear_record_state()!=REAR_IDLE||sample_record_state()!=SAMPLE_RECORD_IDLE){s->busy.store(false);return 0;}
    sample_record_release(0);s->record_config=*config;s->requested_epoch=s->epoch.load();s->multirecord=true;s->record_complete.store(0);s->cancel_requested.store(0);s->overwrite=overwrite;s->stop_requested.store(0);s->phase.store(1);s->command.store(1);
    if(resample_queue_wake(s->queue))return 1;
    s->command.store(0);s->phase.store(0);s->busy.store(false);return 0;
}
extern "C" int sample_record_native_result(unsigned pads[3],unsigned*count,int64_t*tick,uintptr_t*sequence,unsigned*to_seq){
    auto*s=session.load();if(!s)return 0;
    if(s->independent.load()){
        for(unsigned g=0;g<s->groups.load();++g){auto*child=s->children[g].load();if(child&&child->record_complete.exchange(0,std::memory_order_acq_rel)){
            if(!model(child))return 0;
            *count=child->destinations;std::memcpy(pads,child->targets,sizeof child->targets);*tick=child->result_tick;*sequence=child->record_config.sequence;*to_seq=child->record_config.to_seq;return 1;}}
        return 0;
    }
    if(!s->record_complete.exchange(0,std::memory_order_acq_rel))return 0;
    if(!model(s))return 0;
    *count=s->destinations;std::memcpy(pads,s->targets,sizeof s->targets);*tick=s->result_tick;*sequence=s->record_config.sequence;*to_seq=s->record_config.to_arrange?0:s->record_config.to_seq;return 1;
}
extern "C" int sample_record_native_take_info(sample_record_take_info*out){auto*s=session.load();if(!out||!s||!model(s)||!s->take_info.count)return 0;*out=s->take_info;return 1;}
extern "C" void sample_record_native_cancel(){auto*s=session.load();
 if(s&&s->independent.load()){rear_native_stop();return;}if(s&&s->multirecord){s->cancel_requested.store(1);s->stop_requested.store(1);}sample_record_cancel();}
#endif
extern "C" unsigned rear_native_occupied() { auto *s = session.load(); return s ? s->occupied.load() : 0; }
extern "C" unsigned rear_native_bank_occupied(unsigned bank) {
    auto *s = session.load();
    if (!s || !s->live.load() || bank >= 8) return 0;
    void *things = FIELD(s->copy,0x78,void *);
    void *program = things ? FIELD(things,0xb8,void *) : nullptr;
    if (!program) return 0;
    unsigned occupied = 0;
    for (unsigned pad = 0; pad < 16; ++pad) {
        void *instrument = native<void *(*)(void *,int)>(0x286bbe0)(program,(int)(bank*16+pad));
        if (instrument && native<int(*)(void *)>(0x2804760)(instrument)) occupied |= 1u << pad;
    }
    return occupied;
}
extern "C" unsigned rear_native_status() { auto *s = session.load(); return s ? s->status.load() : 0; }
extern "C" const char *rear_native_message() {
    static thread_local char text[128]; auto *s = session.load(); if (!s) return "Rear input not ready: reselect Rear";
    std::lock_guard<std::mutex> lock(s->message_mutex); std::memcpy(text,s->message,sizeof(text)); return text;
}
extern "C" void rear_native_clear() { auto *s = session.load(); if (!s || s->busy.load()) return; rear_record_release(1); message(s,0,""); }

#include "freeze_resources.inc"
#include "pad_freeze_submit.inc"
#include "arrange_export_submit.inc"

extern "C" int rear_rendered_sample_can_assign(unsigned pad,uint64_t epoch){
 auto*s=session.load();if(!s||!s->live.load()||s->busy.load()||!s->copy||pad>=128||epoch!=pt_epoch())return 0;
 void*things=FIELD(s->copy,0x78,void*);void*program=things?FIELD(things,0xb8,void*):nullptr;
 void*instrument=program?native<void*(*)(void*,int)>(0x286bbe0)(program,(int)pad):nullptr;
 return instrument&&!native<int(*)(void*)>(0x2804760)(instrument);
}
static int rear_rendered_sample_apply(const char*path,unsigned pad,uint64_t epoch){try{
 if(!path||path[0]!='/'||!rear_rendered_sample_can_assign(pad,epoch))return 0;
 auto*live=session.load();auto owned=std::make_shared<Session>();auto*s=owned.get();s->copy=live->copy;s->services=live->services;
 s->properties=FIELD(s->copy,0xc8,void*);void*things=FIELD(s->copy,0x78,void*);s->program=things?FIELD(things,0xb8,void*):nullptr;s->pool=s->properties?FIELD(s->properties,0x1278,void*):nullptr;
 s->loader=live->loader?live->loader:lookup(s->services,image+0x6e08dd0);
#ifdef MPC_MULTI_INPUT_STAGE3
 s->parent=live;s->epoch.store(live->epoch.load());
#endif
 s->start_epoch=s->epoch.load();
 if(!s->loader||!s->pool||!s->program||!model(s))return 0;
 auto command=std::shared_ptr<Assignment>(new Assignment(s,"Audio block to pad"),dispose);command->owned_session=owned;command->rendered_epoch=epoch;
 command->table[0]=reinterpret_cast<uintptr_t>(dispose);command->table[1]=reinterpret_cast<uintptr_t>(dispose);command->table[8]=reinterpret_cast<uintptr_t>(perform);command->table[9]=reinterpret_cast<uintptr_t>(undo);FIELD(command.get(),0,uintptr_t*)=command->table.data();
 uint64_t file=0;uintptr_t sample[2]{};native<void(*)(void*,const char*)>(0xf535c0)(&file,path);
 try{rear_load_sample(s->loader,&file,sample,image+0x1df3db0,44100.f);}catch(...){native<void(*)(void*)>(0xf0a290)(&file);pad_assignment_release(image,sample);throw;}
 native<void(*)(void*)>(0xf0a290)(&file);
 pad_commit_context context{image,s->properties,s->program,FIELD(s->copy,0x70,void*),s->pool,command.get(),valid_assignment,nullptr,nullptr};
 auto*part=pad_commit_prepare(&context,sample,pad,0);pad_assignment_release(image,sample);if(!part)return 0;
 command->parts[command->count++]=part;if(!model(s)||epoch!=pt_epoch())return 0;
 return native<int(*)(void*,const void*)>(0x19d0a00)(FIELD(s->copy,0x68,void*),&command)==0;
 }catch(...){return 0;}}

extern "C" int rear_rendered_sample_assign(const char*path,unsigned pad,uint64_t epoch){
 auto*s=session.load();if(!path||path[0]!='/'||strnlen(path,sizeof rendered_pad_request.path)>=sizeof rendered_pad_request.path||!s||!s->queue||!rear_rendered_sample_can_assign(pad,epoch))return 0;
 int idle=0;if(!rendered_pad_request.state.compare_exchange_strong(idle,4,std::memory_order_acq_rel))return 0;
 snprintf(rendered_pad_request.path,sizeof rendered_pad_request.path,"%s",path);rendered_pad_request.pad=pad;rendered_pad_request.epoch=epoch;rendered_pad_request.state.store(1,std::memory_order_release);
 if(!resample_queue_wake(s->queue)){int queued=1;if(rendered_pad_request.state.compare_exchange_strong(queued,0))return 0;}
 return 1;
}
extern "C" int rear_rendered_sample_poll(){
 int state=rendered_pad_request.state.load(std::memory_order_acquire);
 if(state==1){auto*s=session.load();if(!s||!s->live.load()||pt_epoch()!=rendered_pad_request.epoch){int queued=1;rendered_pad_request.state.compare_exchange_strong(queued,-1);state=rendered_pad_request.state.load(std::memory_order_acquire);}}
 if(state==1||state==3||state==4)return 1;
 if(state==2||state==-1){rendered_pad_request.state.store(0,std::memory_order_release);return state;}
 return 0;
}
extern "C" void rear_rendered_sample_cancel(){int queued=1;rendered_pad_request.state.compare_exchange_strong(queued,-1,std::memory_order_acq_rel);}
