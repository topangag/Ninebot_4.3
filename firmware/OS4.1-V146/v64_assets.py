from pathlib import Path
import re,hashlib,json
out=Path('build/asuka-os3-v64')
out.mkdir(exist_ok=True)
def omit(k):
    if not k.startswith('skin/asuka_os/'):return False
    n=k.split('/')[-1]
    return bool(re.fullmatch(r'(?:arc_[lr]_(?:in|out)_(?:ok|warn|caut)|glow_(?:caut_)?[lr]|bike_icon|lbl_radar|ring_(?:big|hint|row|sel)|v_(?:(?:cat|sub|pg)\d+|apply|cancel|choose|dot|editbar|focus|locked|mark|now|saved)|v39_(?:[89]|1[0-8]|2[01])|hud(?:00[234]|01[6-9]|02[01]|13[2-9]|14[0-6]))\.png',n))
if __name__=='__main__':
    exec(open("compile_os3_v63.py",encoding="utf8").read().split("import os, re")[0])
    from build_os2_v26 import read_rom
    d=read_rom(Path("build/asuka-os3-v63/asuka_os26.rfs").read_bytes()[128:])
    removed={k:hashlib.sha256(v).hexdigest() for k,v in sorted(d.items()) if omit(k)}
    (out/'omit.json').write_text(json.dumps(removed,indent=2))
    print(len(removed),sum(len(d[k]) for k in removed))

