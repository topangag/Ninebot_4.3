from pathlib import Path as P
import os,sys,json,io,subprocess as sp,hashlib
from PIL import Image
base=P(__file__).resolve().parent
k=base.parent
os.chdir(k)
sys.path.insert(0,str(k.parent/'emulator'))
from rom import read_rom
d=P('build/asuka-os3-v146')
a=P('build/v146-audit')
a.mkdir(exist_ok=True)
rep=json.loads((d/'build_report.json').read_text('utf8'))
c=rep['safe_slot_candidate']
assert rep['vehicle_release']==False and c['partition_count']==2
assert [x['name'] for x in c['partitions']]==['RAW TFT','RAW TFATFS']
assert c['partitions'][1]['target_path']=='/data/asuka/asuka_os26.rfs'
sha=lambda v:hashlib.sha256(v).hexdigest()
assert sha(next(d.glob('*SAFE*')).read_bytes())==c['checksums']['sha256']
r=(d/'asuka_os26.rfs').read_bytes()
assert sha(r)==c['partitions'][1]['sha256']
m=read_rom(r[128:])['skin/asuka_os/mios.rfs']
(a/'theme.bin').write_bytes(m[:4096])
files=read_rom(m[4096:])
for i in range(36):
 im=Image.open(io.BytesIO(files[f'boot/{i:03d}.jpg']))
 im.load()
 assert im.size==(480,272) and not im.info.get('progressive')
for id in (246,247,252,253):
 im=Image.open(io.BytesIO(files[f'a/{id}.png']));im.load()
 assert im.size==((22,22) if id%2==0 else (36,19))
print('PASS candidate/ROMFS hashes, partition report, 36 boot JPEGs and four gear assets',flush=True)
sp.run(['build/asuka-os3-v146-host/host_v146_test.exe',a/'theme.bin'],check=True)
# Compile the actual slot transaction with fault-injecting file operations.
def run(version):
 s=P(f'os3_v{version}/theme_net.h').read_text('utf8')
 code=s[s.index('unsigned prior=theme_slot;'):s.index('changed = 1;',s.index('unsigned prior=theme_slot;'))]
 src=r"""
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
static unsigned theme_slot,target_slot,using_backup,slot_allowed=1;
static int files[7],fail,ack;
static struct {int is_builtin,mounted,generation;}g_theme;
static struct {int fd;}g_trfs={1};
static struct {int theme_id,param1;}hdr;
#define theme_hdr() (&hdr)
#define SLOT_FILE (2*theme_slot)
#define THEME_BACKUP (SLOT_FILE+1)
#define N3_THEME_STAGING_FILE 6
#define N3_O_RDONLY 0
#define TLOAD_OK 0
#define TLOAD_ERR_NO_FILE 1
#define TLOAD_ERR_MOUNT 2
#define TCMD_ACK 1
#define TCMD_ERR 0
#define tnet_fail_stage(a,b) ((void)0)
#define tnet_send_reply(a,b,c) (ack=(a))
#define lv_image_cache_drop(x) ((void)0)
#define theme_romfs_close() ((void)0)
#define theme_net_before_swap() ((void)0)
#define theme_hide() ((void)0)
#define theme_load_path(x) (fail==3)
#define theme_romfs_open(x) (files[x] && fail!=2)
#define theme_restore_on_boot() ((void)0)
#define n3_posix_open(x,y,z) (files[x]?10:-1)
#define n3_posix_close(x) 0
#define n3_posix_unlink(x) (files[x]=0)
static int n3_posix_rename(unsigned x,unsigned y){
 if(!files[x] || (fail==1 && x==6))return -1;
 files[y]=files[x];files[x]=0;return 0;
}
static int commit(void){
""" + code + r"""
return 1;}
int main(void){
 for(int slot=0;slot<3;slot++)for(int old=0;old<2;old++)for(fail=0;fail<4;fail++){
  for(int i=0;i<6;i++)files[i]=0;
  g_theme.is_builtin=1;theme_slot=0;target_slot=slot+1;ack=0;
  files[slot*2]=old;files[6]=2;
  int ok=commit();
  if(!slot&&!old&&!fail)printf("V%d MiOS to empty A: %s\n",VERSION,ok?"ACK":"ERROR");
  if(VERSION==145)return ok;
  assert(ack==!fail && ok==!fail && !files[6]);
  if(ok)assert(files[2*slot]==2 && theme_slot==slot);
  if(fail&&old)assert(files[2*slot]==1||files[2*slot+1]==1);
 }
 puts("PASS 24 empty, replacement and failure cases across A/B/C");
}
"""
 p=a/f'transaction{version}.c'
 p.write_text(src)
 exe=p.with_suffix('.exe')
 sp.run([r'C:/openfruit/toolchains/llvm/23.1.6/bin/clang.exe',f'-DVERSION={version}',p,'-o',exe],check=True)
 sp.run([exe],check=True)
for v in (145,146):run(v)
