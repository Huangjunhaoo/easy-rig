# SPDX-License-Identifier: AGPL-3.0-only
"""Original neutral linear NAM preamp and small, synthetic speaker IR."""
from pathlib import Path
import math, json, wave, struct
dest=Path(__file__).resolve().parents[1]/'Factory'
dest.mkdir(exist_ok=True)
model=dict(version='0.7.0',architecture='Linear',sample_rate=48000,metadata={'name':'ECAmp Studio Clean'},
 config=dict(receptive_field=5,bias=False,implementation='auto',in_channels=1,out_channels=1),
 weights=[1.032,0.264,-0.078,-0.042,-0.018])
(dest/'ECAmp Studio Clean.nam').write_text(json.dumps(model,indent=2)+'\n')
# Original filters, no captured samples. High pass, two low passes and a mid lift.
x=[1.]+[0.]*2047
for freq,Q,kind in [(81,.82,'hp'),(4780,.80,'lp'),(6650,.65,'lp'),(1670,.94,'peak')]:
 w=2*math.pi*freq/48000;c=math.cos(w);a=math.sin(w)/(2*Q);g=10**(2.4/40)
 d=1+a;b1=-2*c;b2=1-a
 if kind=='hp': k=(1+c)/2; co=(k,-2*k,k)
 if kind=='lp': k=(1-c)/2; co=(k,2*k,k)
 if kind=='peak': co=(1+a*g,-2*c,1-a*g);d=1+a/g;b2=1-a/g
 y=[]
 for i in range(len(x)):
  y.append((sum(k*x[i-j] for j,k in enumerate(co) if j<=i)-b1*(y[-1] if i else 0)-b2*(y[-2] if i>1 else 0))/d)
 x=y
with wave.open(str(dest/'ECAmp Compact Cab.wav'),'wb') as f:
 f.setparams((1,2,48000,len(x),'NONE','not compressed'))
 f.writeframes(struct.pack('<%dh'%len(x),*(round(114750*v) for v in x)))
