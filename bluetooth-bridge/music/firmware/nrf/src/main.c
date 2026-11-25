/* SPDX-License-Identifier: Apache-2.0 */
#include "adapter.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <SEGGER_RTT.h>
#include <zephyr/random/random.h>
#include <hal/nrf_clock.h>
#include <nrfx_clock.h>
atomic_t host_flags,ear_flags,link_errors,pcm_frames,pcm_peak,pairing_token,test_mode,reset_epoch;
uint32_t boot_id;
K_MUTEX_DEFINE(name_mutex);
char pair_name[64]="CYBT OpenEarable Bridge";
char pair_hardware_revision[16];
volatile uint32_t bridge_pair_request;
extern atomic_t pcm_input_frames,pcm_underflows,pcm_overflows,pcm_queue_depth,pcm_rate_ppm;
extern atomic_t pcm_recoveries,pcm_process_max_us,pcm_timer_misses,pcm_snapshot_state;
extern volatile uint32_t pcm_input_rate;
extern atomic_t audio_tx_packets,audio_tx_errors;
static const struct device *gpio0=DEVICE_DT_GET(DT_NODELABEL(gpio0));
static const struct device *console=DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
void adapter_led(unsigned index,bool on){gpio_pin_set(gpio0,28+index,!on);}
static void command(const char *s)
{
 if(!strcmp(s,"PAIR"))earables_pair();
 else if(!strcmp(s,"RECONNECT"))earables_resume();
 else if(!strcmp(s,"SUSPEND"))earables_suspend();
 else if(!strcmp(s,"RESET"))earables_reset();
 else if(!strcmp(s,"RADIO"))earables_radio_status();
 else if(!strcmp(s,"CAPTURE"))atomic_set(&pcm_snapshot_state,1);
 else if(!strcmp(s,"RATE 44100"))pcm_input_rate=44100;
 else if(!strcmp(s,"RATE 48000"))pcm_input_rate=48000;
 else if(*s)printk("COMMAND unknown %s\n",s);
}
int main(void)
{
 int e=nrfx_clock_divider_set(NRF_CLOCK_DOMAIN_HFCLK,NRF_CLOCK_HFCLK_DIV_1);
 if(e){printk("CPU clock error=%d\n",e);return -EIO;}
 for(unsigned i=0;i<4;i++)gpio_pin_configure(gpio0,28+i,GPIO_OUTPUT_HIGH);
 gpio_pin_configure(gpio0,23,GPIO_INPUT|GPIO_PULL_UP);
 boot_id=sys_rand32_get();
 printk("CYBT -> OpenEarable music bridge, NCS 3.3.3; CYBT remains I2S master\n");
 earables_init();
 int err=pcm_init();printk("PCM init=%d\n",err);if(err)return err;
 int64_t pressed=0,report=0;bool fired=false;char line[80];unsigned used=0;
 for(;;) {
  int64_t now=k_uptime_get();
  if(bridge_pair_request){bridge_pair_request=0;earables_pair();}
  if(!gpio_pin_get(gpio0,23)) {
   if(!pressed)pressed=now;
   if(!fired && now-pressed>=5000){fired=true;earables_pair();}
  }else{
   if(pressed&&!fired&&now-pressed>=50)earables_resume();
   pressed=0;fired=false;
  }
  char ch;unsigned char uc;
  while((device_is_ready(console)&&!uart_poll_in(console,&uc)) || SEGGER_RTT_Read(0,&uc,1)) {
   ch=(char)uc;
   if(ch=='\n'||ch=='\r'){line[used]=0;command(line);used=0;}
   else if(used<sizeof(line)-1)line[used++]=ch;
  }
  adapter_led(0,(now/1000)%2);
  adapter_led(1,(atomic_get(&ear_flags)&OE_EAR_PAIRING)?(now/200)%2:(atomic_get(&ear_flags)&OE_EAR_CONNECTED));
  adapter_led(2,atomic_get(&host_flags)&OE_HOST_PLAYING);
  adapter_led(3,atomic_get(&ear_flags)&OE_EAR_STREAMING);
  if(now-report>=5000){report=now;
   printk("STATUS in=%ld out=%ld peak=%ld queue=%ld ppm=%ld under=%ld over=%ld recover=%ld tx=%ld txerr=%ld cpu_us=%ld missed=%ld ear=%ld\n",
    (long)atomic_get(&pcm_input_frames),(long)atomic_get(&pcm_frames),(long)atomic_get(&pcm_peak),
    (long)atomic_get(&pcm_queue_depth),(long)atomic_get(&pcm_rate_ppm),(long)atomic_get(&pcm_underflows),
    (long)atomic_get(&pcm_overflows),(long)atomic_get(&pcm_recoveries),(long)atomic_get(&audio_tx_packets),
    (long)atomic_get(&audio_tx_errors),(long)atomic_get(&pcm_process_max_us),(long)atomic_get(&pcm_timer_misses),
    (long)atomic_get(&ear_flags));
  }
  k_sleep(K_MSEC(20));
 }
}
