// SPDX-License-Identifier: GPL-3.0-only
// Looks inside a program record, to tell a BRAINS program from any other file of
// that length. Encoding: SPECK64/128 in CBC mode, as in tools/brains_codec.py
// (BRAINIAC, MIT; parameters from authornull/metamorph-romulus).
const rol=(v,n)=>((v<<n)|(v>>>(32-n)))>>>0, ror=(v,n)=>((v>>>n)|(v<<(32-n)))>>>0;
const roundKeys=(()=>{
  const raw=new DataView(new TextEncoder().encode('-MakeLoveNotWar-').buffer);
  const w=[0,4,8,12].map(i=>raw.getUint32(i,true)),out=[];
  for(let i=0;i<27;i++){
    out.push(w[0]);const j=1+i%3;
    w[j]=(((ror(w[j],8)+w[0])>>>0)^i)>>>0;w[0]=(rol(w[0],3)^w[j])>>>0;
  }
  return out.reverse();
})();
export function decode(record,length){
  const from=new DataView(record.buffer,record.byteOffset,length),out=new Uint8Array(length),to=new DataView(out.buffer);
  let p0=0x11223344,p1=0x55667788;
  for(let i=0;i<length;i+=8){
    const c0=from.getUint32(i,true),c1=from.getUint32(i+4,true);let y=c0,x=c1;
    for(const k of roundKeys){y=ror((y^x)>>>0,3);x=rol((((x^k)>>>0)-y)>>>0,8);}
    to.setUint32(i,(y^p0)>>>0,true);to.setUint32(i+4,(x^p1)>>>0,true);p0=c0;p1=c1;
  }
  return out;
}
export function looksLikeProgram(record){
  if(record.length!==262208)return false;
  const v=new DataView(decode(record,24).buffer),u=i=>v.getUint32(i,true);
  const size=u(0),stack=u(16),reset=u(20);
  return u(8)===0xefacefac&&size>=0x10000&&size<=0x40000&&
    stack>0x20000000&&stack<=0x24080000&&(reset&1)===1&&reset>=0x24000000&&reset<0x24000000+size;
}
