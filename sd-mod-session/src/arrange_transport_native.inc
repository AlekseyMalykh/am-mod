/* First backend: preserve the existing asynchronous Song/Seq128 lifecycle.
 * Only this adapter supplies native clock callbacks to Arrange consumers. */
static unsigned arrange_transport_native_state(void*user){(void)user;return step_native_transport_state?step_native_transport_state():0;}
static int64_t arrange_transport_native_clock(void*user,uint64_t*serial,unsigned*running){(void)user;return step_native_arrange_clock_ticks?step_native_arrange_clock_ticks(serial,running):-1;}
static void arrange_transport_native_play(void*user,int64_t from){(void)user;arrange_play_start(from);}
static void arrange_transport_native_stop(void*user,int signal){(void)user;arrange_play_stop(signal);}
static const struct am_arrange_transport_backend arrange_transport_backend={AM_ARRANGE_TRANSPORT_NATIVE_SEQUENCE,
 arrange_transport_native_state,arrange_transport_native_clock,arrange_transport_native_play,arrange_transport_native_stop,NULL};
static unsigned arrange_transport_state(void){
 if(arrange_own&&am_arrange_playback_clock){unsigned run=0;int64_t tick=am_arrange_playback_clock(NULL,&run);return tick>=0?(2u|(run?1u:0u)):0;}
 return am_arrange_transport_state(&arrange_transport_backend);
}
static int64_t arrange_own_clock(uint64_t*,unsigned*);
static int64_t arrange_transport_clock(uint64_t*serial,unsigned*running){return arrange_own?arrange_own_clock(serial,running):am_arrange_transport_clock(&arrange_transport_backend,serial,running);}
static void arrange_transport_play(int64_t from){am_arrange_transport_play(&arrange_transport_backend,from);}
extern void am_arrange_independent_clear(void) __attribute__((weak));
static void arrange_transport_stop(int signal){if(am_arrange_independent_clear)am_arrange_independent_clear();am_arrange_transport_stop(&arrange_transport_backend,signal);}
