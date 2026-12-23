#ifndef AM_USB_AUDIO_PACK_H
#define AM_USB_AUDIO_PACK_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
/* Bounded, allocation-free conversion. Select the format once per buffer.
 * Signed PCM rounds toward zero, matching the existing adapter exactly. */
static inline int32_t am_usb_quantize(float v,double scale){
 if(!isfinite(v))return 0;
 if(v>=1.f)return (int32_t)(scale-1.);
 if(v<=-1.f)return (int32_t)-scale;
 return (int32_t)((double)v*scale);
}
static inline void am_usb_put16(unsigned char*p,float v){int16_t x=(int16_t)am_usb_quantize(v,32768.);memcpy(p,&x,2);}
static inline void am_usb_put24(unsigned char*p,float v){int32_t x=am_usb_quantize(v,8388608.);memcpy(p,&x,4);}
static inline void am_usb_put32(unsigned char*p,float v){int32_t x=am_usb_quantize(v,2147483648.);memcpy(p,&x,4);}
static inline void am_usb_put3(unsigned char*p,float v){uint32_t x=(uint32_t)am_usb_quantize(v,8388608.);p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);}
static inline void am_usb_putf(unsigned char*p,float v){if(!isfinite(v))v=0;memcpy(p,&v,4);}
static inline void am_usb_putd(unsigned char*p,float v){double x=isfinite(v)?(double)v:0.;memcpy(p,&x,8);}
/* stride is the full request size for planar output, even for partial FIFO data. */
static inline void am_usb_pack(unsigned char*out,const float*in,unsigned have,unsigned stride,unsigned channels,int format,int planar){
#define AM_PACK_LOOP(BYTES,PUT) do{ \
 if(planar){for(unsigned c=0;c<channels;++c)for(unsigned f=0;f<have;++f)PUT(out+((size_t)c*stride+f)*(BYTES),in[(size_t)f*channels+c]);} \
 else{for(size_t i=0;i<(size_t)have*channels;++i)PUT(out+i*(BYTES),in[i]);} \
 }while(0)
 switch(format){
 case 2:AM_PACK_LOOP(2,am_usb_put16);break;
 case 6:AM_PACK_LOOP(4,am_usb_put24);break;
 case 10:AM_PACK_LOOP(4,am_usb_put32);break;
 case 14:AM_PACK_LOOP(4,am_usb_putf);break;
 case 16:AM_PACK_LOOP(8,am_usb_putd);break;
 case 32:AM_PACK_LOOP(3,am_usb_put3);break;
 }
#undef AM_PACK_LOOP
}
#endif
