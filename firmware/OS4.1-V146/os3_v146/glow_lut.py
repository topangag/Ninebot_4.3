from pathlib import Path
import math
def smooth(t):
 t=min(1,max(0,t))
 return t*t*(3-2*t)
def lut(name,a):
 return 'static const uint16_t '+name+'[]={'+','.join(str(round(x*256)) for x in a)+'};\n'
(Path(__file__).resolve().parent/'glow_lut.h').write_text('/* Q8 profiles from mios_assets._light, x=160..239 mirrored. */\n'+
 lut('skirt_x',[31*math.exp(-.5*((x-239.5)/54)**2) for x in range(160,240)])+
 lut('core_x',[smooth((x-159.5)/80) for x in range(160,240)])+
 lut('skirt_y',[math.exp(-.5*((y-221)/22)**2)*smooth((248-y)/22) for y in range(192,240)])+
 lut('core_y',[smooth((y-192)/30)*smooth((239-y)/16) for y in range(192,240)])+
 lut('pulse_q8',[18+5*math.cos(math.tau*i/24) for i in range(24)]))
