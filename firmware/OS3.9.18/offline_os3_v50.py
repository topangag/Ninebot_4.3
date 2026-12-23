import sys
sys.path.append(sys.prefix+"/Lib/site-packages")
"""Keep simulator containers in a non-flashable compressed envelope at rest."""
import gzip, hashlib, json, os
from pathlib import Path
from build_os3_v50 import OUT

def seal():
    report = OUT / 'build_report.json'
    r = json.loads(report.read_text('utf8'))
    q = r['qemu_build']
    path = OUT / 'simulator/Asuka-OS3-OS3918-QEMU.sim'
    assert Path(q['path']).resolve() == path.resolve()
    old = path.read_bytes()
    digest = lambda x: hashlib.sha256(x).hexdigest()
    if old.startswith(b'\x1f\x8b'):
        raw = gzip.decompress(old)
        packed = old
    else:
        raw = old
        packed = gzip.compress(raw, compresslevel=6, mtime=0)
    if digest(raw) != q['checksums']['sha256'] or gzip.decompress(packed) != raw:
        raise ValueError('Unexpected simulator fingerprint')
    if old != packed:
        tmp = path.with_suffix('.sim.tmp')
        tmp.write_bytes(packed)
        if gzip.decompress(tmp.read_bytes()) != raw:
            raise ValueError('Simulator archive verification')
        os.replace(tmp, path)
    q.update(storage='gzip offline only, checksums reference inner bytes', archive_sha256=digest(packed))
    report.write_text(json.dumps(r, ensure_ascii=False, indent=2), 'utf8')

if __name__ == '__main__':
    seal()

