#include "src/voice_guard.c"
#include <assert.h>
#include <sched.h>
static pthread_mutex_t model=PTHREAD_MUTEX_INITIALIZER;
static _Atomic unsigned program_active,entered,release_started,allow_exit,native_calls;
static void native_release(void*p){(void)p;assert(!atomic_load(&program_active));atomic_fetch_add(&native_calls,1);}
static void*audio_model(void*p){(void)p;pthread_mutex_lock(&render_lock);++audio_owner_depth;atomic_store(&entered,1);pthread_mutex_lock(&model);assert(voice_guard_program_enter());atomic_store(&program_active,1);atomic_store(&program_active,0);voice_guard_program_leave();pthread_mutex_unlock(&model);--audio_owner_depth;pthread_mutex_unlock(&render_lock);return NULL;}
static void*audio_program(void*p){(void)p;pthread_mutex_lock(&render_lock);++audio_owner_depth;assert(voice_guard_program_enter());atomic_store(&program_active,1);atomic_store(&entered,1);while(!atomic_load(&allow_exit))sched_yield();atomic_store(&program_active,0);voice_guard_program_leave();--audio_owner_depth;pthread_mutex_unlock(&render_lock);return NULL;}
static void*ui_release(void*p){(void)p;atomic_store(&release_started,1);release_all(NULL);return NULL;}
int main(void){
 pthread_mutexattr_t attr;assert(!pthread_mutexattr_init(&attr));assert(!pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE));assert(!pthread_mutex_init(&render_lock,&attr));assert(!pthread_mutex_init(&program_lock,&attr));pthread_mutexattr_destroy(&attr);image=1;release_original=(uintptr_t)native_release;
 assert(!voice_guard_program_enter());
 // UI holds the native model mutex, audio holds render and waits for model:
 // timeout must finish without waiting for the whole audio callback.
 pthread_mutex_lock(&model);pthread_t audio;pthread_create(&audio,NULL,audio_model,NULL);while(!atomic_load(&entered))sched_yield();release_all(NULL);assert(atomic_load(&native_calls)==1&&!atomic_load(&program_active));pthread_mutex_unlock(&model);pthread_join(audio,NULL);
 // Once Program admission has happened, the timeout must NOT permit a UI
 // Release All to free a voice during our borrowed native operations.
 atomic_store(&entered,0);pthread_create(&audio,NULL,audio_program,NULL);while(!atomic_load(&entered))sched_yield();pthread_t ui;pthread_create(&ui,NULL,ui_release,NULL);while(!atomic_load(&release_started))sched_yield();
 struct timespec delay={0,350000000};nanosleep(&delay,NULL);assert(atomic_load(&native_calls)==1);atomic_store(&allow_exit,1);pthread_join(audio,NULL);pthread_join(ui,NULL);assert(atomic_load(&native_calls)==2);
 assert(!voice_guard_program_owned()&&!voice_guard_lifetime_unsafe_active());
 puts("PASS Program render fence: Release All cannot cross admitted voice operations even after render timeout; native model/render lock inversion completes; recursive owner-only admission; legacy timeout policy retained, no fictitious model lease");
}
