from pathlib import Path
from playwright.sync_api import sync_playwright
p=Path(__file__).resolve().parent
with sync_playwright() as w:
 b=w.chromium.launch(channel='chrome')
 page=b.new_page()
 page.set_content((p/'note.svg').read_text())
 rows=page.evaluate("""async()=>{
 let im=new Image();im.src='data:image/svg+xml,'+encodeURIComponent(document.querySelector('svg').outerHTML);await im.decode()
 let c=document.createElement('canvas');c.width=800;c.height=848
 let g=c.getContext('2d');g.drawImage(im,0,0,800,848)
 let d=g.getImageData(0,0,800,848).data
 return Array.from({length:106},(_,y)=>Array.from({length:100},(_,x)=>{
 let v=0;for(let r=0;r<8;r++)for(let j=0;j<8;j++)v+=d[((y*8+r)*800+x*8+j)*4+3];return Math.round(v/64)
 }))
}""")
 b.close()
# Pack fractional coverage at 1/16 opacity. Store only nonzero runs.
out=[]
for row in rows:
 runs=[]
 for x,a in enumerate(row):
  level=round(15*a/255)
  if not level: continue
  if runs and runs[-1][1]==x and level==runs[-1][2]:runs[-1][1]+=1
  else:runs.append([x,x+1,level])
 out.append(len(runs))
 for x,e,l in runs:out.extend([x,e,l])
print(len(out))
(p/'note.h').write_text('/* 8x supersampled note.svg; rows of count, (start,end,coverage). */\nstatic const unsigned char pan_note[]={\n'+'\n'.join(','.join(map(str,out[i:i+28]))+',' for i in range(0,len(out),28))+'\n};\n')
