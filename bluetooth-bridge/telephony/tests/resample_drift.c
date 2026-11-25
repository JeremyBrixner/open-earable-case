/* SPDX-License-Identifier: Apache-2.0 */
#include "resample.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static struct stereo_src s;
int main(int argc,char **argv)
{
 unsigned rate=atoi(argv[1]);int drift=atoi(argv[2]);
 src_init(&s,rate);if(argc>3)s.target=atoi(argv[3]);int16_t in[1000],out[320];
 for(unsigned j=0;j<1000;j+=2){in[j]=1000;in[j+1]=-2000;}
 uint64_t before=0;int correction=0;unsigned valid=0;
 for(unsigned k=0;k<6000;k++){
  uint64_t end=(uint64_t)(k+1)*rate*(1000000+drift)/100000000;
  size_t count=end-before;assert(count<=500);before=end;
  src_push(&s,in,count);
  int gain=argc>4?atoi(argv[4]):3;
  int wanted=((int)src_depth(&s)-(int)s.target)*gain;
  if(wanted>1500)wanted=1500;if(wanted< -1500)wanted=-1500;
  correction+=(wanted-correction)/16;
  if(src_pop(&s,out,160,correction)){
   valid++;
   if(k>100)for(unsigned j=0;j<320;j+=2){assert(abs(out[j]-1000)<=1);assert(abs(out[j+1]+2000)<=1);}
  }
 }
 assert(valid>5990);assert(!s.underflows&&!s.overflows);
 assert(abs(correction-drift)<30);
 printf("PASS drift input=%u offset=%d ppm correction=%d depth=%zu valid=%u under=%u over=%u\n",rate,drift,correction,src_depth(&s),valid,s.underflows,s.overflows);
}
