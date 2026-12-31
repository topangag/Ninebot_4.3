const {createCanvas}=require('../build/asuka-os2-v29/node_modules/@napi-rs/canvas');
const c=createCanvas(36,26),g=c.getContext('2d');
g.fillStyle='#e1edf9';g.beginPath();g.roundRect(0,0,36,26,5);g.fill();
g.fillStyle='#0d1520';g.font='bold 22px Arial';g.textAlign='center';g.fillText('P',18,21);
require('fs').writeFileSync(__dirname+'/v39_22.png',c.toBuffer('image/png'));
