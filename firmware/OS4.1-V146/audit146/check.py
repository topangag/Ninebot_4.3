from pathlib import Path as P
import os, sys, re, struct, threading

base = P(__file__).resolve().parent
kit = base.parent
sys.path.extend([sys.prefix + '/Lib/site-packages', str(kit.parents[4] / '.venv-sandbox/Lib/site-packages')])
os.chdir(kit.parent / 'emulator')
sys.path.insert(0, os.getcwd())
import qemu_board as qb

build_dir = kit / 'build/asuka-os3-v146'
fw = build_dir / 'Asuka-OS4-OS41-V146-SAFE-SLOT.bin'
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
events=[(4300,1,0,0),(5350,1,1,0),(6400,1,1,1),(7450,0,0,0)]
def io(g,t,p):
 if events and t>=events[0][0]:
  _,h,park,rev=events.pop(0)
  for key,v in [(0xe81d01,h),(0x01a83501,park),(0x00500a01,rev)]:p.append(('call',qb.SET_EXCHANGED_DATA,key,v))
 if t>=8500 and t<10500:
  g.memory(A_PAGE,struct.pack('<I',4 if t<9400 else 0))
 if rows and t-rows[-1][0]<100:return
 d=u32(g,dc);r=u32(g,tr)
 if not d:return
 row=[t,u8(g,A_PROFILE+47),u32(g,bound),u32(g,total),s32(g,idx),u32(g,d+124),u32(g,r+200) if r else None,u32(g,A_VSYNC_FL),u32(g,A_VSYNC_TO),u32(g,A_PAGE),u32(g,d+52),u32(g,d+60)]
 rows.append(row)
 if t>11100:stop.set()
r=qb.run(tick_limit=11800,stop_event=stop,ota_path=fw,power_on=True,strict_display=True,fast_idle=True,os2_io=io,scenario=[],telemetry=dict(speed=0,battery=86,gear=7,tcs_onoff=1,bt_ble=1,props=[(0x00500a01,0),(0x01a83501,0)]))
out=dict(sha=hashlib.sha256(fw.read_bytes()).hexdigest(),stop=r['stop'],mepc=r.get('mepc'),fields='tick wallpaper bound total idx route gear flush timeout page activeMs swaps',rows=rows)
(base/'qemu.json').write_text(json.dumps(out))
print(r['stop'],r.get('mepc'),len(rows),rows[::9],rows[-1:])
assert not r.get('mepc') and rows
