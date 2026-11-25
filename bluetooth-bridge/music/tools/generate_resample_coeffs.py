from pathlib import Path
import numpy as np
out=Path(__file__).resolve().parents[1]/'firmware/nrf/src/resample_coeffs.h'
rows=[]
for phase in range(256):
 x=np.arange(32)-15-phase/256
 h=.9*np.sinc(.9*x)*np.blackman(32);h/=h.sum()
 q=np.rint(h*32768).astype(int);q[np.argmax(np.abs(q))]+=32768-q.sum()
 assert q.min()>=-32768 and q.max()<=32767 and q.sum()==32768
 rows.append(' {'+','.join(map(str,q))+'}')
out.write_text('/* SPDX-License-Identifier: Apache-2.0\n * Generated 32-tap/256-phase Blackman-windowed sinc; cutoff=0.45 Fs.\n * Q15 unity DC gain in every phase. Generator is saved with the project. */\n#pragma once\n#include <stdint.h>\nstatic const int16_t src_coeffs[256][32]={\n'+',\n'.join(rows)+'\n};\n')
