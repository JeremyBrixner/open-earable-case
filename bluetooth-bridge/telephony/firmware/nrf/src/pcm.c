/* SPDX-License-Identifier: Apache-2.0 */
#include "adapter.h"
#include "resample.h"
#include <zephyr/drivers/i2s.h>
#include <stdlib.h>
static const struct device *dev=DEVICE_DT_GET(DT_NODELABEL(i2s0));
#define WIRE_FRAMES 160
#define WIRE_BYTES (WIRE_FRAMES*2*sizeof(int16_t))
K_MEM_SLAB_DEFINE_STATIC(rx_slab,WIRE_BYTES,10,4);
K_MEM_SLAB_DEFINE_STATIC(tx_slab,WIRE_BYTES,8,4);
static struct stereo_src down_src,up_src;
static K_MUTEX_DEFINE(src_mutex);
static K_SEM_DEFINE(output_tick,0,1);
static struct k_timer output_timer;
static int16_t converted[PCM_SAMPLES*2],microphone[PCM_SAMPLES*2];
static int16_t incoming[WIRE_FRAMES*2],returning[WIRE_FRAMES*2];
atomic_t pcm_input_frames,pcm_underflows,pcm_overflows,pcm_queue_depth,pcm_rate_ppm;
atomic_t pcm_recoveries,pcm_process_max_us,pcm_timer_misses;
atomic_t mic_peak,mic_underflows,mic_overflows,mic_queue,mic_ppm,wire_tx_errors;
volatile uint32_t pcm_input_rate=8000;
volatile uint32_t call_input_channel;
atomic_t pcm_snapshot_state;
int16_t pcm_snapshot[PCM_SAMPLES*2*10];
/* Frozen raw RX/TX blocks; no concurrent DMA reads when debugging. */
atomic_t call_wire_snapshot_state;
int16_t call_wire_rx[WIRE_FRAMES*2*10],call_wire_tx[WIRE_FRAMES*2*10];
static void tick(struct k_timer *t)
{
 if(k_sem_count_get(&output_tick))atomic_inc(&pcm_timer_misses);
 k_sem_give(&output_tick);
}
static int write_silence(void)
{
 void *b;int e=k_mem_slab_alloc(&tx_slab,&b,K_NO_WAIT);if(e)return e;
 memset(b,0,WIRE_BYTES);e=i2s_write(dev,b,WIRE_BYTES);
 if(e)k_mem_slab_free(&tx_slab,b);
 return e;
}
static int start_wire(void)
{
 int e=write_silence();if(!e)e=write_silence();
 if(!e)e=i2s_trigger(dev,I2S_DIR_BOTH,I2S_TRIGGER_START);
 return e;
}
static void receive(void *a,void *b,void *c)
{
 int64_t last=0;int32_t correction=0;unsigned capture_block=0;
 for(;;) {
  void *block=NULL;size_t bytes=0;
  int e=i2s_read(dev,&block,&bytes);
  if(e==-EAGAIN){atomic_set(&host_flags,0);continue;}
  if(e){
   atomic_inc(&pcm_recoveries);atomic_inc(&link_errors);
   i2s_trigger(dev,I2S_DIR_BOTH,I2S_TRIGGER_DROP);
   k_sleep(K_MSEC(20));e=start_wire();
   if(e)k_sleep(K_MSEC(100));
   continue;
  }
  size_t frames=MIN(bytes/(2*sizeof(int16_t)),WIRE_FRAMES);
  const int16_t *wire=block;
  /* HFP mono duplicated to both renderers; CHANNEL selects the valid wire slot. */
  unsigned channel=call_input_channel & 1;
  for(size_t i=0;i<frames;i++)incoming[2*i]=incoming[2*i+1]=wire[2*i+channel];
  int64_t now=k_uptime_get();
  k_mutex_lock(&src_mutex,K_FOREVER);
  if((last && now-last>100) || down_src.input_rate!=pcm_input_rate){
   src_init(&down_src,pcm_input_rate);src_init_rates(&up_src,16000,pcm_input_rate);up_src.target=960;correction=0;
  }
  src_push(&down_src,incoming,frames);
  int wanted=CLAMP(((int)src_depth(&up_src)-(int)up_src.target)*4,-1500,1500);
  correction+=(wanted-correction)/16;
  src_pop(&up_src,returning,frames,correction);
  atomic_set(&mic_queue,src_depth(&up_src));atomic_set(&mic_ppm,correction);
  atomic_set(&mic_underflows,up_src.underflows);atomic_set(&mic_overflows,up_src.overflows);
  atomic_set(&pcm_overflows,down_src.overflows);
  k_mutex_unlock(&src_mutex);
  if(atomic_get(&call_wire_snapshot_state)==1){capture_block=0;atomic_set(&call_wire_snapshot_state,2);}
  if(atomic_get(&call_wire_snapshot_state)==2 && frames==WIRE_FRAMES){
   memcpy(call_wire_rx+capture_block*WIRE_FRAMES*2,wire,WIRE_BYTES);
   memcpy(call_wire_tx+capture_block*WIRE_FRAMES*2,returning,WIRE_BYTES);
   if(++capture_block==10)atomic_set(&call_wire_snapshot_state,3);
  }
  k_mem_slab_free(&rx_slab,block);
  void *out=NULL;e=k_mem_slab_alloc(&tx_slab,&out,K_NO_WAIT);
  if(!e){memcpy(out,returning,frames*2*sizeof(int16_t));e=i2s_write(dev,out,frames*2*sizeof(int16_t));if(e)k_mem_slab_free(&tx_slab,out);}
  if(e)atomic_inc(&wire_tx_errors);
  last=now;atomic_add(&pcm_input_frames,frames);
  atomic_set(&host_flags,OE_HOST_CONNECTED|OE_HOST_PLAYING);
 }
}
static void transmit(void *a,void *b,void *c)
{
 unsigned snapshot_block=0;int32_t correction=0;
 for(;;){
  k_sem_take(&output_tick,K_FOREVER);uint32_t begin=k_cycle_get_32();
  k_mutex_lock(&src_mutex,K_FOREVER);
  int wanted=CLAMP(((int)src_depth(&down_src)-(int)down_src.target)*3,-1500,1500);
  correction+=(wanted-correction)/16;
  src_pop(&down_src,converted,PCM_SAMPLES,correction);
  atomic_set(&pcm_queue_depth,src_depth(&down_src));atomic_set(&pcm_rate_ppm,correction);
  atomic_set(&pcm_underflows,down_src.underflows);
  k_mutex_unlock(&src_mutex);
  if(atomic_get(&pcm_snapshot_state)==1){snapshot_block=0;atomic_set(&pcm_snapshot_state,2);}
  if(atomic_get(&pcm_snapshot_state)==2){
   memcpy(pcm_snapshot+snapshot_block*PCM_SAMPLES*2,converted,sizeof(converted));
   if(++snapshot_block==10)atomic_set(&pcm_snapshot_state,3);
  }
  int peak=0;for(unsigned i=0;i<PCM_SAMPLES*2;i++)peak=MAX(peak,abs(converted[i]));
  atomic_set(&pcm_peak,peak);atomic_inc(&pcm_frames);
  earables_send(converted);
  uint32_t us=k_cyc_to_us_floor32(k_cycle_get_32()-begin);
  if(us>atomic_get(&pcm_process_max_us))atomic_set(&pcm_process_max_us,us);
 }
}
/* Decode at the actual incoming ISO packet cadence. The ASRC then follows
 * the independent CYBT clock, rather than accumulating packets on a local timer. */
static void capture_microphone(void *a,void *b,void *c)
{
 for(;;){
  if(earables_wait_microphone())continue;
  earables_capture(microphone);
  int peak=0;for(unsigned i=0;i<PCM_SAMPLES*2;i++)peak=MAX(peak,abs(microphone[i]));
  atomic_set(&mic_peak,peak);
  if(atomic_get(&host_flags)&OE_HOST_PLAYING){
   k_mutex_lock(&src_mutex,K_FOREVER);
   src_push(&up_src,microphone,PCM_SAMPLES);
   k_mutex_unlock(&src_mutex);
  }
 }
}
static K_THREAD_STACK_DEFINE(rx_stack,4096);
static K_THREAD_STACK_DEFINE(tx_stack,8192);
static K_THREAD_STACK_DEFINE(mic_stack,4096);
static struct k_thread rx_thread,tx_thread,mic_thread;
int pcm_init(void)
{
 if(!device_is_ready(dev))return -ENODEV;
 src_init(&down_src,pcm_input_rate);src_init_rates(&up_src,16000,pcm_input_rate);up_src.target=960;
 struct i2s_config cfg={.word_size=16,.channels=2,.format=I2S_FMT_DATA_FORMAT_I2S,
  .options=I2S_OPT_BIT_CLK_SLAVE|I2S_OPT_FRAME_CLK_SLAVE,.frame_clk_freq=8000,
  .block_size=WIRE_BYTES,.timeout=100,.mem_slab=&rx_slab};
 int e=i2s_configure(dev,I2S_DIR_RX,&cfg);cfg.mem_slab=&tx_slab;
 if(!e)e=i2s_configure(dev,I2S_DIR_TX,&cfg);
 if(!e)e=start_wire();
 if(e)return e;
 k_thread_create(&rx_thread,rx_stack,K_THREAD_STACK_SIZEOF(rx_stack),receive,NULL,NULL,NULL,2,0,K_NO_WAIT);
 k_thread_create(&tx_thread,tx_stack,K_THREAD_STACK_SIZEOF(tx_stack),transmit,NULL,NULL,NULL,3,0,K_NO_WAIT);
 k_thread_create(&mic_thread,mic_stack,K_THREAD_STACK_SIZEOF(mic_stack),capture_microphone,NULL,NULL,NULL,4,0,K_NO_WAIT);
 k_timer_init(&output_timer,tick,NULL);k_timer_start(&output_timer,K_MSEC(10),K_MSEC(10));
 printk("CALL PCM wire 8k/16bit duplex; LE 16k CYBT master: P1.04 CLK P1.05 WS P1.06 RX P1.07 TX\n");
 return 0;
}
