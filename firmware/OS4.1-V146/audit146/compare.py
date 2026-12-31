from pathlib import Path as P
import os, sys, re, struct, threading

base = P(__file__).resolve().parent
kit = base.parent
sys.path.extend([sys.prefix + '/Lib/site-packages', str(kit.parents[4] / '.venv-sandbox/Lib/site-packages')])
os.chdir(kit.parent / 'emulator')
sys.path.insert(0, os.getcwd())
import qemu_board as qb

v=int(sys.argv[1]);assert v in (145,146)
build_dir = kit / f'build/asuka-os3-v{v}'
fw = build_dir / f'Asuka-OS4-OS41-V{v}-SAFE-SLOT.bin'
layout = (build_dir / 'fw_real/custom_module.map').read_text('utf8')

def sym(name):
    m = re.search(rf'(?m)^ *([0-9a-f]+) .* +{re.escape(name)}(?: =| *$)', layout)
    assert m, f'Missing symbol {name}'
    return int(m.group(1), 16)

A_GE_REQ     = sym('ge_requested')
A_PAGE       = sym('page')
A_RING_SUB   = sym('ring_sub')
A_PROFILE    = sym('profile')
A_VSYNC_FL   = sym('g_lv_vsync_flushes')
A_VSYNC_TO   = sym('g_lv_vsync_timeouts')
orig_tel = qb.build_telemetry_commands
qb.build_telemetry_commands = lambda t: orig_tel(t) + [('call', qb.SET_EXCHANGED_DATA, k, v) for k, v in (t or {}).get('props', [])]

def u32(g, a): return int.from_bytes(g.read_memory(a, 4), 'little')
def u8(g, a):  return g.read_memory(a, 1)[0]
def s32(g, a): return int.from_bytes(g.read_memory(a, 4), 'little', signed=True)

import json,hashlib
rows=[]
stop=threading.Event()
dc,tr,bound,total,idx=map(sym,['g_dc','g_trc','boot_bound','boot_total','intro_boot_idx'])
from PIL import Image
cg=sym('g_rt')+36
events=[(3200,1,0,0),(3950,0,0,1),(4700,0,0,0)]
pages=[(5100,10),(6050,8),(7000,4),(7950,8)]
shots=[(1730,'boot'),(3800,'H'),(4550,'R'),(5750,'music'),(6800,'home'),(7700,'settings')]
def io(g,t,p):
 if events and t>=events[0][0]:
  _,h,park,rev=events.pop(0)
  for key,val in [(0xe81d01,h),(0x01a83501,park),(0x00500a01,rev)]:p.append(('call',qb.SET_EXCHANGED_DATA,key,val))
 if pages and t>=pages[0][0]:
  _,x=pages.pop(0)
  g.memory(A_PAGE,struct.pack('<I',4 if x==4 else 0))
  g.memory(A_RING_SUB,struct.pack('<I',2 if x==10 else 0))
 if shots and t>=shots[0][0]:
  _,name=shots.pop(0)
  de=qb.read_de_state(g);addr=int(de['rect0_addr'],16)
  if addr and de['rect0_stride']==960 and de['ui_enabled'] and de['rect0_enabled']:
   Image.frombytes('RGB',(480,272),bytes(g.read_memory(addr,261120)),'raw','BGR;16').save(base/f'{v}-{name}.png')
 if rows and t-rows[-1][0]<60:return
 d=u32(g,dc);r=u32(g,tr);c=u32(g,cg)
 if not d or not c:return
 a=struct.unpack('<H2xBB2xH12xBB',g.read_memory(c+120,24))
 rows.append([t,u32(g,bound),u32(g,r+200) if r else None,u32(g,A_VSYNC_FL),u32(g,A_VSYNC_TO),u32(g,d+52),u32(g,d+60),*a])
 if t>8900:stop.set()
r=qb.run(tick_limit=9600,stop_event=stop,ota_path=fw,power_on=True,strict_display=True,fast_idle=True,os2_io=io,scenario=[],telemetry=dict(speed=0,battery=86,gear=7,tcs_onoff=1,bt_ble=1,props=[(0x00500a01,0),(0x01a83501,0)]))
out=dict(sha=hashlib.sha256(fw.read_bytes()).hexdigest(),stop=r['stop'],mepc=r.get('mepc'),fields='tick bound gear flush timeout activeMs swaps seq from to firstMs reason steps',rows=rows)
(base/f'compare{v}.json').write_text(json.dumps(out))
print(v,r['stop'],r.get('mepc'),len(rows),list({x[7]:x for x in rows}.values()))
assert not r.get('mepc') and rows
