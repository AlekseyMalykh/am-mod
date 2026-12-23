#include "src/fx_own.h"
#include <stdlib.h>
/* This integration fixture exercises real external DSP and the real exchange.
 * No native/own effect is requested; entering one is a test failure. */
int fx_own_is(uint32_t id){(void)id;return 0;}
int fx_own_retired(uint32_t id){(void)id;return 0;}
void*fx_own_create(uint32_t id,double rate,const float*p){(void)id;(void)rate;(void)p;abort();}
void fx_own_destroy(void*p){(void)p;abort();}
float fx_own_process(void*p,float*s,size_t n){(void)p;(void)s;(void)n;abort();}
int fx_own_can_update(uint32_t id,const float*a,const float*b){(void)id;(void)a;(void)b;return 0;}
void fx_own_update(void*p,const float*v){(void)p;(void)v;abort();}
