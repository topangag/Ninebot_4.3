const {createCanvas}=require('../build/asuka-os2-v29/node_modules/@napi-rs/canvas');
const c=createCanvas(48,16),g=c.getContext('2d');
g.fillStyle='#5df7a6';
g.font='bold 12px Arial';
g.textAlign='center';
g.fillText('READY',24,13);
process.stdout.write(c.toBuffer('image/png'));
