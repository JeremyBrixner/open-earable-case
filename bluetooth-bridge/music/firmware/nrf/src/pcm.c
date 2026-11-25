/* SPDX-License-Identifier: Apache-2.0 */
#include "adapter.h"
#include "resample.h"
#include <zephyr/drivers/i2s.h>
#include <stdlib.h>
static const struct device *dev=DEVICE_DT_GET(DT_NODELABEL(i2s0));
#define RX_FRAMES 240
#define RX_BYTES (RX_FRAMES*2*sizeof(int32_t))
K_MEM_SLAB_DEFINE_STATIC(rx_slab,RX_BYTES,12,4);
static struct stereo_src converter;
static K_MUTEX_DEFINE(src_mutex);
static K_SEM_DEFINE(output_tick,0,1);
static struct k_timer output_timer;
static int16_t converted[PCM_SAMPLES*2],incoming[RX_FRAMES*2];
atomic_t pcm_input_frames,pcm_underflows,pcm_overflows,pcm_queue_depth,pcm_rate_ppm;
atomic_t pcm_recoveries,pcm_process_max_us,pcm_timer_misses;
volatile uint32_t pcm_input_rate=44100;
/* Triggered capture of ten complete resampled output frames, before encoding. */
atomic_t pcm_snapshot_state;
int16_t pcm_snapshot[PCM_SAMPLES*2*10];
static void tick(struct k_timer *t)
{
 if(k_sem_count_get(&output_tick))atomic_inc(&pcm_timer_misses);
 k_sem_give(&output_tick);
}
static void receive(void *a,void *b,void *c)
{
 int64_t last=0;
 for(;;) {
  void *block=NULL;size_t bytes=0;
  int e=i2s_read(dev,&block,&bytes);
  if(e==-EAGAIN) {atomic_set(&host_flags,0);continue;}
  if(e) {
   atomic_inc(&pcm_recoveries);atomic_inc(&link_errors);k_sleep(K_MSEC(20));
   e=i2s_trigger(dev,I2S_DIR_RX,I2S_TRIGGER_PREPARE);
   if(!e)e=i2s_trigger(dev,I2S_DIR_RX,I2S_TRIGGER_START);
   if(e)k_sleep(K_MSEC(100));
   continue;
  }
  size_t frames=MIN(bytes/(2*sizeof(int32_t)),RX_FRAMES);
  const int32_t *wire=block;
  for(size_t i=0;i<frames*2;i++)incoming[i]=(int16_t)(wire[i]>>16);
  k_mem_slab_free(&rx_slab,block);
  int64_t now=k_uptime_get();
  k_mutex_lock(&src_mutex,K_FOREVER);
  if((last && now-last>100) || converter.input_rate!=pcm_input_rate) {
   src_init(&converter,pcm_input_rate);
  }
  src_push(&converter,incoming,frames);
  atomic_set(&pcm_overflows,converter.overflows);
  k_mutex_unlock(&src_mutex);
  last=now;atomic_add(&pcm_input_frames,frames);
  atomic_set(&host_flags,OE_HOST_CONNECTED|OE_HOST_PLAYING);
 }
}
static void transmit(void *a,void *b,void *c)
{
 unsigned snapshot_block=0;int32_t correction=0;
 for(;;) {
  k_sem_take(&output_tick,K_FOREVER);
  uint32_t begin=k_cycle_get_32();
  k_mutex_lock(&src_mutex,K_FOREVER);
  int depth=(int)src_depth(&converter);
  int wanted=CLAMP((depth-(int)converter.target)*3,-1500,1500);
  correction+=(wanted-correction)/16;
  bool valid=src_pop(&converter,converted,PCM_SAMPLES,correction);
  atomic_set(&pcm_queue_depth,src_depth(&converter));
  atomic_set(&pcm_rate_ppm,correction);
  atomic_set(&pcm_underflows,converter.underflows);
  k_mutex_unlock(&src_mutex);
  /* PCM stays at 48 kHz even when Classic is paused; send silence then. */
  if(!valid)memset(converted,0,sizeof(converted));
  if(atomic_get(&pcm_snapshot_state)==1) {
   snapshot_block=0;atomic_set(&pcm_snapshot_state,2);
  }
  if(atomic_get(&pcm_snapshot_state)==2) {
   memcpy(pcm_snapshot+snapshot_block*PCM_SAMPLES*2,converted,sizeof(converted));
   if(++snapshot_block==10)atomic_set(&pcm_snapshot_state,3);
  }
  int peak=0;
  for(unsigned i=0;i<PCM_SAMPLES*2;i++)peak=MAX(peak,abs(converted[i]));
  atomic_set(&pcm_peak,peak);atomic_inc(&pcm_frames);
  earables_send(converted);
  uint32_t us=k_cyc_to_us_floor32(k_cycle_get_32()-begin);
  if(us>atomic_get(&pcm_process_max_us))atomic_set(&pcm_process_max_us,us);
 }
}
static K_THREAD_STACK_DEFINE(rx_stack,4096);
static K_THREAD_STACK_DEFINE(tx_stack,8192);
static struct k_thread rx_thread,tx_thread;
int pcm_init(void)
{
 if(!device_is_ready(dev))return -ENODEV;
 src_init(&converter,pcm_input_rate);
 struct i2s_config cfg={.word_size=32,.channels=2,
  .format=I2S_FMT_DATA_FORMAT_I2S,
  .options=I2S_OPT_BIT_CLK_SLAVE|I2S_OPT_FRAME_CLK_SLAVE,
  .frame_clk_freq=48000,.block_size=RX_BYTES,.timeout=100,.mem_slab=&rx_slab};
 int e=i2s_configure(dev,I2S_DIR_RX,&cfg);
 if(!e)e=i2s_trigger(dev,I2S_DIR_RX,I2S_TRIGGER_START);
 if(e)return e;
 k_thread_create(&rx_thread,rx_stack,K_THREAD_STACK_SIZEOF(rx_stack),receive,NULL,NULL,NULL,2,0,K_NO_WAIT);
 k_thread_create(&tx_thread,tx_stack,K_THREAD_STACK_SIZEOF(tx_stack),transmit,NULL,NULL,NULL,3,0,K_NO_WAIT);
 k_timer_init(&output_timer,tick,NULL);k_timer_start(&output_timer,K_MSEC(10),K_MSEC(10));
 printk("PCM CYBT slave input=%u output=48000 RX-only SCK=P1.04 WS=P1.05 DIN=P1.06\n",pcm_input_rate);
 return 0;
}
