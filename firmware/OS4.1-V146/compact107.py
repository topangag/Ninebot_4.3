"""Try alternative lossless PNG row filters without changing the LVGL color format."""
from compact104 import compact as baseline, pixels, root, hashlib, zlib, struct, zz
cache=root/'build/compact107'
def encode(v):
    cache.mkdir(exist_ok=True)
    path=cache/hashlib.sha256(v).hexdigest()
    if not path.exists():
        mode,(w,h),raw=pixels(v)
        assert mode=='RGBA'
        stride=w*4
        rows=[raw[i:i+stride] for i in range(0,len(raw),stride)]
        variants=[]
        for i,row in enumerate(rows):
            top=rows[i-1] if i else bytes(stride)
            left=bytes(4)+row[:-4]
            ul=bytes(4)+top[:-4]
            def paeth(a,b,c):
                x,y,z=abs(b-c),abs(a-c),abs(a+b-2*c)
                return a if x<=y and x<=z else b if y<=z else c
            variants.append([bytes([0])+row]+[bytes([j])+bytes((d-p)&255 for d,p in zip(row,pred)) for j,pred in enumerate((left,top,[(a+b)//2 for a,b in zip(left,top)],[paeth(a,b,c) for a,b,c in zip(left,top,ul)]),1)])
        streams=[b''.join(r[i] for r in variants) for i in range(5)]
        streams.append(b''.join(min(r,key=lambda x:sum(min(b,256-b) for b in x[1:])) for r in variants))
        s=min(streams,key=lambda x:len(zlib.compress(x,9)))
        b=zz.compress(s,numiterations=18)
        out=v[:33]+struct.pack('>I',len(b))+b'IDAT'+b+struct.pack('>I',zlib.crc32(b'IDAT'+b))+v[-12:]
        path.write_bytes(min((v,out),key=len))
    out=path.read_bytes()
    assert v[8:33]==out[8:33] and pixels(v)==pixels(out)
    return out
def eligible(k,v):
    return k.endswith('.png') and len(v)>1500 and v[24:29]==bytes([8,6,0,0,0])
def compact(files):
    return {k:encode(v) if eligible(k,v) else v for k,v in baseline(files).items()}
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    from build_os3_v107 import read_rom
    files=read_rom((root/'build/asuka-os3-v106/asuka_os26.rfs').read_bytes()[128:])
    data=[v for k,v in files.items() if eligible(k,v)]
    with ProcessPoolExecutor(5) as pool:
        print('saved',sum(map(len,data))-sum(map(len,pool.map(encode,data))))
