// Integer, world-anchored material field. Coordinates are native pixels.
// Soil shares its body with grass. Ore-bearing rock shares the stone body.
function family(i){
 return i===1?2:i>=10&&i<=14?3:i;
}
function natural(i){return i>0&&i<15}
function noise(x,y){
 let h=Math.imul(x,0x1f123bb5)^Math.imul(y,0x5f356495);
 h=Math.imul(h^(h>>>16),0x7feb352d);
 return (h^(h>>>15))>>>0
}
function field(x,y,read=get){
 const tx=x>>4,ty=y>>4,id=read(tx,ty),a=family(id);
 if(!natural(id))return a;
 const dx=(x&15)<8?-1:1,dy=(y&15)<8?-1:1;
 const u=Math.min(x&15,15-(x&15)),v=Math.min(y&15,15-(y&15));
 const b=family(read(tx+dx,ty)),c=family(read(tx,ty+dy)),d=family(read(tx+dx,ty+dy));
 if(a===b&&a===c&&a===d)return a;
 // Preserve exposed contours, construction edges and grass caps.
 if((!natural(b)&&u<3)||(!natural(c)&&v<3)||(!natural(d)&&u+v<4)
    ||(id===1&&!read(tx,ty-1)&&(y&15)<6))return a;
 // Perturb sampling in two scales. Noise uses world coordinates across chunks.
 const h=noise(x>>2,y>>2),j=noise(x>>1,y>>1);
 const wx=Math.max(0,15-2*u+dx*((h%7)-3+(j%5)-2));
 const wy=Math.max(0,15-2*v+dy*(((h>>>8)%7)-3+((j>>>8)%5)-2));
 const score=t=>((a===t?(32-wx)*(32-wy):0)+(b===t?wx*(32-wy):0)
     +(c===t?(32-wx)*wy:0)+(d===t?wx*wy:0))
     +(t===8?124:t===2?80:t===4?66:t===3?-50:0);
 let winner=a,best=score(a);
 for(const t of [b,c,d]){
   if(!natural(t)||t===winner)continue;
   const s=score(t);
   if(s>best){winner=t;best=s}
 }
 return winner
}
const textures={};
function prepareTextures(){
 const scratch=document.createElement('canvas');scratch.width=256;scratch.height=144;
 const c=scratch.getContext('2d');
 for(const a of assets){
   c.clearRect(0,0,256,144);c.drawImage(images[a.id],0,0);
   textures[a.id]=new Uint32Array(c.getImageData(0,0,256,144).data.buffer)
 }
}
function blendScene(){
 const w=16*W,h=16*H,stride=w+2;
 const ids=new Uint8Array(stride*(h+2));
 const buf=ctx.getImageData(0,0,w,h),pixels=new Uint32Array(buf.data.buffer);
 for(let y=-1;y<=h;y++)for(let x=-1;x<=w;x++)
   ids[(y+1)*stride+x+1]=field(X*16+x,Y*16+y);
 for(let y=0;y<h;y++)for(let x=0;x<w;x++){
   const k=y*w+x,p=(y+1)*stride+x+1,t=ids[p];
   if(!natural(t))continue;
   const gx=X*16+x,gy=Y*16+y,tx=gx>>4,ty=gy>>4;
   const id=get(tx,ty),src=family(id);
   const l=ids[p-1],r=ids[p+1],n=ids[p-stride],s=ids[p+stride];
   if(t===src&&t===l&&t===r&&t===n&&t===s)continue;
   if(id===1&&!get(tx,ty-1)&&(gy&15)<6)continue;
   const frame=lookup[255]+47*(noise(tx,ty)%3);
   if(t!==src)pixels[k]=textures[t][((frame>>4)*16+(gy&15))*256+(frame%16)*16+(gx&15)];
   // Use actual palette entries for the broken contact rim.
   const edge=z=>natural(z)&&z!==t;
   if((edge(n)||edge(l))&&(t===3||t===9||t===7))
     pixels[k]=tones[t][2];
   else if((edge(s)||edge(r))&&t!==3&&t!==9&&t!==7)
     pixels[k]=tones[t][2];
   else if((edge(n)||edge(l))&&noise(gx>>1,gy>>1)%3!==0)
     pixels[k]=tones[t][4];
 }
 ctx.putImageData(buf,0,0)
}
if(typeof module!=='undefined')module.exports={field,family,natural};
