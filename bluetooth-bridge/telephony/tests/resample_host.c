/* SPDX-License-Identifier: Apache-2.0 */
#include "resample.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static struct stereo_src s;
int main(int argc,char **argv)
{
 unsigned rate=argc>1?atoi(argv[1]):16000;
 src_init(&s,rate);
 int16_t input[1000],output[320];
 /* Constant gain and safe silence on empty input. */
 assert(!src_pop(&s,output,160,0));
 for(unsigned i=0;i<320;i++)assert(output[i]==0);
 for(unsigned i=0;i<1000;i+=2){input[i]=12345;input[i+1]=-23456;}
 for(unsigned n=0;n<6;n++)src_push(&s,input,500);
 assert(src_pop(&s,output,160,0));
 for(unsigned i=0;i<320;i+=2){assert(abs(output[i]-12345)<=1);assert(abs(output[i+1]+23456)<=1);}
 /* Force wrap/overrun, then verify safe recovery. */
 for(unsigned n=0;n<30;n++)src_push(&s,input,500);
 assert(s.overflows>0);assert(src_depth(&s)<SRC_CAPACITY);
 assert(src_pop(&s,output,160,0));
 src_init(&s,rate);
 unsigned source=0,valid=0;
 for(unsigned frame=0;frame<500;frame++) {
  unsigned end=(uint64_t)(frame+1)*rate/100;
  unsigned count=end-source;assert(count<=500);
  for(unsigned i=0;i<count;i++) {
   input[2*i]=lrint(10000*sin(2*M_PI*1000*(source+i)/rate));
   input[2*i+1]=lrint(8000*sin(2*M_PI*2000*(source+i)/rate));
  }
  source=end;src_push(&s,input,count);
  if(src_pop(&s,output,160,0)){
   valid++;
   if(frame>=100)fwrite(output,sizeof(output),1,stdout);
  }
 }
 assert(valid>=490);assert(s.underflows==0);assert(s.overflows==0);
 fprintf(stderr,"PASS rate=%u valid=%u depth=%zu under=%u over=%u\n",rate,valid,src_depth(&s),s.underflows,s.overflows);
}
