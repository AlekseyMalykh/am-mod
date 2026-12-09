#include "src/usb_audio.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static float input[AM_USB_CAPACITY];
static float output[AM_USB_CAPACITY*AM_USB_CHANNELS];
static const float*channels[AM_USB_CHANNELS];

static void snapshot(uint64_t d[AM_USB_RING_DIAG_COUNT])
{
    usb_audio_diag_read(d);
}

int main(void)
{
    uint64_t d[AM_USB_RING_DIAG_COUNT];

    snapshot(d);
    for(unsigned i=0;i<AM_USB_RING_DIAG_COUNT;++i)
        assert(d[i]==0);

    for(unsigned i=0;i<AM_USB_CHANNELS;++i)
        channels[i]=input;

    for(unsigned i=0;i<AM_USB_CAPACITY;++i)
        input[i]=.25f;

    usb_audio_enable(1);

    /* Initial generation handshake. */
    usb_audio_capture(channels,128);

    assert(usb_audio_peek(output,128)==0);

    snapshot(d);

    assert(d[0]==1);
    assert(d[1]==1);
    assert(d[2]==128);
    assert(d[7]==1);

    /* Publish a complete ring. */
    usb_audio_capture(channels,AM_USB_CAPACITY);

    snapshot(d);
    assert(d[6]==AM_USB_CAPACITY);

    /* Overflow must drop the complete incoming block. */
    usb_audio_capture(channels,128);

    snapshot(d);
    assert(d[4]==1);
    assert(d[5]==128);
    assert(d[6]==AM_USB_CAPACITY);

    /* Overflow must not corrupt existing PCM. */
    assert(usb_audio_peek(output,128)==128);

    for(unsigned i=0;i<128*AM_USB_CHANNELS;++i)
        assert(output[i]==.25f);

    usb_audio_consume(128);

    snapshot(d);
    assert(d[8]==128);

    /* Released capacity can be reused. */
    usb_audio_capture(channels,128);

    snapshot(d);
    assert(d[6]==AM_USB_CAPACITY+128);
    assert(d[4]==1);

    /* Invalid capture is separate from overflow. */
    usb_audio_capture(NULL,128);
    usb_audio_capture(channels,0);
    usb_audio_capture(channels,AM_USB_CAPACITY+1);

    snapshot(d);
    assert(d[3]==3);
    assert(d[4]==1);

    /* Reset discards the old generation. */
    usb_audio_reset();
    usb_audio_capture(channels,64);

    assert(usb_audio_peek(output,128)==0);

    snapshot(d);

    assert(d[0]==2);
    assert(d[1]==2);
    assert(d[2]==192);
    assert(d[7]==2);

    /* New generation: only freshly published PCM. */
    usb_audio_capture(channels,64);

    assert(usb_audio_peek(output,128)==64);
    usb_audio_consume(64);

    snapshot(d);
    assert(d[8]==192);

    /* Disabled capture must not publish new PCM. */
    usb_audio_enable(0);

    uint64_t before[AM_USB_RING_DIAG_COUNT];
    snapshot(before);

    usb_audio_capture(channels,128);

    snapshot(d);
    assert(!memcmp(before,d,sizeof d));

    puts("PASS USB Ring diagnostics: reset, generation, overflow, invalid blocks, PCM preservation and disabled capture");

    return 0;
}
