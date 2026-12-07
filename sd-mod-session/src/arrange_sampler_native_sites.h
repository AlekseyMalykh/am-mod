#ifndef AM_ARRANGE_SAMPLER_NATIVE_SITES_H
#define AM_ARRANGE_SAMPLER_NATIVE_SITES_H

#include <stdint.h>

#define AM_SAMPLER_NATIVE_INIT     0x221ef80u
#define AM_SAMPLER_NATIVE_REGISTER 0x286cb10u
#define AM_SAMPLER_NATIVE_RETIRE   0x2229560u

#define AM_SAMPLER_NATIVE_NOTE_OFF 0x221abc0u
#define AM_SAMPLER_NATIVE_FADE     0x221af60u

#define AM_SAMPLER_INIT_WORDS { \
    0xd503233fu, \
    0xa9b67bfdu, \
    0x912ba00au, \
    0x910003fdu  \
}

#define AM_SAMPLER_REGISTER_WORDS { \
    0xd503233fu, \
    0xa9bb7bfdu, \
    0xd2850003u, \
    0x910003fdu  \
}

#define AM_SAMPLER_RETIRE_WORDS { \
    0xd503233fu, \
    0xa9bd7bfdu, \
    0x910003fdu, \
    0xa90153f3u  \
}

#endif
