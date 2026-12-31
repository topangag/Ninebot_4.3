"""Build fixed-stride animation strips. Never bake private cover pixels."""
from PIL import Image,ImageDraw
import io,zlib
def install(base,src):
    build=base.build_skin_rfs
    def wrap(hdr,files):
        raw=bytearray()
        def add(im):
            assert len(raw)%32==0
            raw.extend(im.tobytes('raw','BGRA'))
        def png(name):
            return Image.open(io.BytesIO(files['skin/asuka_os/r_'+name+'.png'])).convert('RGBA')
        def blank(w,h):return Image.new('RGBA',(w,h))
        cover=blank(72,52)
        cover.paste(png('cov_def'),(8,0))
        add(cover)
        disc=blank(160,68)
        d=ImageDraw.Draw(disc)
        d.ellipse((44,0,111,67),fill='#111622',outline='#3B506A')
        d.ellipse((68,24,87,43),fill='#FF541E')
        d.ellipse((75,31,80,36),fill='#0C1018')
        add(disc)
        for i in range(4):add(png('eqf'+str(i)))
        for i in range(7):
            k=blank(24,12)
            high=12-i//3
            top=6-high//2
            ImageDraw.Draw(k).rounded_rectangle((0,top,11+i,top+high-1),6,fill='#F8FAFC')
            add(k)
        # Indexed focus plate. Palette index 2 tracks the live accent.
        for i in range(6):
            a=Image.new('L',(304,36))
            d=ImageDraw.Draw(a)
            d.rounded_rectangle((0,0,295,28+i),8,fill=1,outline=2)
            d.rounded_rectangle((4,6,6,24+i),1,fill=2)
            b=a.tobytes()
            raw.extend((x<<4)|y for x,y in zip(b[::2],b[1::2]))
        assert len(raw)==72*52*4+160*68*4+24*14*16+24*12*28+152*36*6
        track=bytes(raw[:63872])
        menu=bytes(raw[63872:])
        a,b=pack_words(track),pack_words(menu)
        assert len(a)<=72*52*4 and len(b)<=64+152*36
        import re
        note=bytes(map(int,re.findall(r'\d+', (src/'note.h').read_text().split('{')[1])))
        assert len(note)==1444
        files['skin/asuka_os/fx94.raw']=a+b+note
        data=build(hdr,files)
        off=data.index(a+b)
        (src/'fx_layout.h').write_text(
            f'#define NOTE_CRC {zlib.crc32(note)}u\n#define FX_OFF {off}u\n#define FX_M_BYTES {len(a)}u\n#define FX_Q_BYTES {len(b)}u\n'
            f'#define FX_M_CRC {zlib.crc32(track)}u\n#define FX_Q_CRC {zlib.crc32(menu)}u\n')
        return data
    base.build_skin_rfs=wrap

def pack_words(raw):
    # Each run is a 16-bit count followed by one 4-byte word.
    import itertools,struct
    assert len(raw)%4==0
    result=bytearray()
    for word,group in itertools.groupby(raw[i:i+4] for i in range(0,len(raw),4)):
        result.extend(struct.pack('<H',sum(1 for _ in group))+word)
    return bytes(result)
