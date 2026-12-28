// Bake quarter-tile masks for offline packers from the same field used by the UI.
const {field,family}=require('./blend.js');
const assert=require('node:assert/strict');
const ids=[2,3,4,5,6,7,8,9];
const variants=[[0,0],[11,7],[-5,13]];
const quarters=[[0,0],[0,8],[8,0],[8,8]];
const pairs=[];
const bytes=[];
for(const a of ids)for(const b of ids){
 if(a===b)continue;
 pairs.push([a,b]);
 for(const [x,y] of variants)for(const [u,v] of quarters)for(let mask=0;mask<8;mask++){
   const read=(i,j)=>((i===x&&j===y)?a:mask&(i===x?2:j===y?1:4)?b:a);
   for(let j=0;j<8;j++){
     let row=0;
     for(let i=0;i<8;i++){
       const t=field(x*16+u+i,y*16+v+j,read);
       assert(t===a||t===b);
       if(mask===0)assert.equal(t,a);
       row=(row<<1)|Number(t===b);
     }
     bytes.push(row);
   }
 }
}
for(let a=0;a<=15;a++)for(let b=0;b<=15;b++){
 const read=(x,y)=>x===0&&y===0?a:b;
 for(let x=0;x<16;x++)for(let y=0;y<16;y++){
   const t=field(x,y,read);
   if(!a||!b||a===15||b===15||family(a)===family(b))assert.equal(t,family(a));
   assert([family(a),family(b)].includes(t));
 }
}
process.stdout.write(JSON.stringify({pairs,variants,quarters,bytes}));
