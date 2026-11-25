/* SPDX-License-Identifier: Apache-2.0 */
#include "resample.h"
#include <string.h>
#include <limits.h>
#include "resample_coeffs.h"
#include "resample_coeffs_8k.h"
_Static_assert((SRC_CAPACITY&(SRC_CAPACITY-1))==0,"power-of-two ring");
void src_init(struct stereo_src *s,uint32_t rate){src_init_rates(s,rate,16000);}
void src_init_rates(struct stereo_src *s,uint32_t input,uint32_t output)
{
 memset(s,0,sizeof(*s));s->input_rate=input;s->output_rate=output;s->target=input/20;
 s->written=SRC_TAPS;s->position=(uint64_t)(SRC_TAPS/2)<<32;
}
size_t src_depth(const struct stereo_src *s)
{
 return (size_t)(s->written-(s->position>>32));
}
void src_push(struct stereo_src *s,const int16_t *data,size_t frames)
{
 for(size_t i=0;i<frames;i++) {
  if(src_depth(s)>=SRC_CAPACITY-SRC_TAPS) {
   s->position=(s->written-s->target)<<32;s->overflows++;s->primed=false;
  }
  unsigned p=s->written++&(SRC_CAPACITY-1);
  s->samples[p][0]=data[2*i];s->samples[p][1]=data[2*i+1];
 }
}
bool src_pop(struct stereo_src *s,int16_t *out,size_t frames,int32_t ppm)
{
 memset(out,0,frames*2*sizeof(*out));
 if(!s->primed) {
  if(src_depth(s)<s->target+SRC_TAPS)return false;
  /* Start near target latency even after a long period without a consumer. */
  if(src_depth(s)>s->target+SRC_TAPS*2)s->position=(s->written-s->target)<<32;
  s->primed=true;
 }
 uint64_t step=((uint64_t)s->input_rate<<32)/s->output_rate;
 step=(uint64_t)((int64_t)step+(int64_t)step*ppm/1000000);
 uint64_t final=s->position+(frames-1)*step;
 if((final>>32)+SRC_TAPS/2>=s->written) {
  s->underflows++;s->primed=false;return false;
 }
 for(size_t i=0;i<frames;i++) {
  uint64_t center=s->position>>32;
  unsigned phase=(uint32_t)s->position>>(32-8);
  int64_t sum[2]={0,0};
  for(unsigned k=0;k<SRC_TAPS;k++) {
   unsigned index=(center-(SRC_TAPS/2-1)+k)&(SRC_CAPACITY-1);
   int32_t h=(s->input_rate==16000 && s->output_rate==8000) ? src_coeffs_8k[phase][k] : src_coeffs[phase][k];
   sum[0]+=(int32_t)s->samples[index][0]*h;
   sum[1]+=(int32_t)s->samples[index][1]*h;
  }
  for(unsigned ch=0;ch<2;ch++) {
   int64_t v=(sum[ch]+16384)>>15;
   if(v>INT16_MAX)v=INT16_MAX;
   if(v<INT16_MIN)v=INT16_MIN;
   out[2*i+ch]=(int16_t)v;
  }
  s->position+=step;
 }
 return true;
}
