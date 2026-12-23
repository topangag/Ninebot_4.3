const {createCanvas}=require('../build/asuka-os2-v29/node_modules/@napi-rs/canvas');
for(let i=0;i<6;i++){
 const c=createCanvas(104,18),g=c.getContext('2d');
 g.fillStyle=i%2?'#ffffff':'#b5c7d7';
 g.font='bold 15px "Microsoft YaHei"';
 g.fillText('自定义 '+ 'ABC'[i>>1],0,15);
 require('fs').writeFileSync(__dirname+'/v39_'+(16+i)+'.png',c.toBuffer('image/png'));
}
