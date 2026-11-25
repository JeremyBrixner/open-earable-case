/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define SRC_CAPACITY 8192u
#define SRC_TAPS 32u
#define SRC_PHASES 256u
struct stereo_src {
 int16_t samples[SRC_CAPACITY][2];
 uint64_t written,position;
 uint32_t input_rate,output_rate,target,overflows,underflows;
 bool primed;
};
void src_init(struct stereo_src *s,uint32_t rate);
void src_init_rates(struct stereo_src *s,uint32_t input,uint32_t output);
void src_push(struct stereo_src *s,const int16_t *stereo,size_t frames);
size_t src_depth(const struct stereo_src *s);
bool src_pop(struct stereo_src *s,int16_t *out,size_t frames,int32_t ppm);
