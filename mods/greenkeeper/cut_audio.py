"""Rebuild saw_effects.wav from the supplied recording; ffmpeg needed only to recut."""
from pathlib import Path
import math, struct, subprocess, sys, wave, array
rate=22050
raw = subprocess.check_output([sys.argv[2] if len(sys.argv)>2 else 'ffmpeg','-loglevel','error','-i',sys.argv[1],
   '-ac','1','-af','highpass=f=65,lowpass=f=9600','-ar',str(rate),'-f','s16le','-'])
src=array.array('h',raw)
if sys.byteorder!='little':src.byteswap()
# 20 ms frames, same order as the audio controller. Only the trimmed effects ship.
# Two quiet idle passages form a longer loop. Remove the pause before ignition.
clips=[
 ('start',[(4.64,1.10)],.30),
 ('idle',[(11.54,1.62),(18.78,2.14)],.235),
 ('cut',[(20.96,3.04)],.365),
 ('coast',[(31.66,.94)],.30),
 ('stop',[(35.26,1.14)],.49),
]
def mix(a,b,count):
 for j in range(count):
  f=(j+.5)/count*math.pi/2
  a[len(a)-count+j]=a[len(a)-count+j]*math.cos(f)+b[j]*math.sin(f)
 return a+b[count:]
with wave.open('saw_effects.wav','wb') as out:
 out.setparams((1,2,rate,0,'NONE','not compressed'))
 for name,spans,gain in clips:
  data=[]
  for t,d in spans:
   begin=round(t*rate)
   clip=list(src[begin:begin+round(d*rate)])
   assert len(clip)==round(d*rate)
   data=mix(data,clip,2205) if data else clip
  if name=='idle':
   # Wrap the first 100 ms onto the tail, leaving a continuous seam.
   n=2205
   data=mix(data[n:],data[:n],n)
  for j in range(220):
   if name=='start':data[j]*=j/220
   if name=='stop':data[-j-1]*=j/220
  pcm=[round(x*gain) for x in data]
  assert len(pcm)%441==0 and max(map(abs,pcm))<30000
  print(name,len(pcm)//441,'frames, peak',max(map(abs,pcm)),'rms',round(math.sqrt(sum(x*x for x in pcm)/len(pcm))))
  out.writeframes(struct.pack(f'<{len(pcm)}h',*pcm))
