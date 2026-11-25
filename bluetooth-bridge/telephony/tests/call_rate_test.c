#include "resample.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
static struct stereo_src s;
int main(int argc,char **argv){
 unsigned in=atoi(argv[1]),out=atoi(argv[2]);double f=atof(argv[3]);
 src_init_rates(&s,in,out);int16_t a[320],b[320];unsigned valid=0;
 for(unsigned k=0;k<500;k++){
  for(unsigned i=0;i<in/100;i++){a[2*i]=lrint(10000*sin(2*M_PI*f*(k*(in/100)+i)/in));a[2*i+1]=-a[2*i];}
  src_push(&s,a,in/100);
  if(src_pop(&s,b,out/100,0)){valid++;if(k>=100)fwrite(b,2,out/100*2,stdout);}
 }
 assert(valid>490 && !s.underflows && !s.overflows);
 fprintf(stderr,"PASS %u->%u tone %.0f valid=%u\n",in,out,f,valid);
}
