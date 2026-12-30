// SPDX-License-Identifier: GPL-3.0-only
// Implements the community-documented BRAINS USB-loader protocol.
// Reference: nzimas/brainiac, docs/js/brainsota.js (MIT), and rj1804/brainsoup.
// No loader/calibration address is exposed to the UI. No generic memory writes.
import {validPair} from './checks.mjs';
export const usbFilter = {usbVendorId: 0x1397, usbProductId: 0x123c};
const xor = (xs) => xs.reduce((a,b) => a ^ b, 0);
const bytes = (...xs) => Uint8Array.from(xs);
const wait = (ms) => new Promise(resolve => setTimeout(resolve, ms));
const eq = (a,b) => a.length === b.length && a.every((v,i) => v === b[i]);
const ack = bytes(0x79);
async function step(link, message, expected = ack, timeout = 5000) {
  await link.write(message);
  const reply = await link.read(expected.length, timeout);
  if (!eq(reply, expected)) {
    const got = Array.from(reply, v => v.toString(16).padStart(2, '0')).join(' ') || 'niets';
    throw new Error('Onverwacht antwoord van de BRAINS-loader: ' + got + '.');
  }
}
// Reads only: the loader's name and the chip number. Nothing is erased here.
export async function identify(link) {
  await step(link, bytes(0xaa,0x55), bytes(0x79,0x0e,...new TextEncoder().encode('BE_P0E6H_BOOT8'),0x79));
  await step(link, bytes(0x7f));
  await step(link, bytes(0x02,0xfd), bytes(0x79,1,4,0x21,0x79));
}
// After identify(). An error from here on has .erased: true once the erase may have begun.
export async function writeIdentified(link, data, program, report = () => {}, pause = wait) {
  if (!validPair(data, program)) throw new Error('Bestandsformaat klopt niet.');
  let erased = false;
  try {
    report('Geheugen wissen', 0);
    await step(link, bytes(0x44,0xbb));
    erased = true;
    await step(link, bytes(0xff,0xff,0), ack, 40000);
    for (let second=60; second>0; second--) {
      report('Wachten: '+second+' s',0);
      await pause(1000);
    }
    const total = data.length + program.length;
    let sent = 0;
    for (const [image, base] of [[data,0x90040000],[program,0x24000000]]) {
      for(let offset=0;offset<image.length;offset+=32){
        const block=image.subarray(offset,offset+32);
        const addr=bytes((base+offset)>>>24,(base+offset)>>>16,(base+offset)>>>8,base+offset);
        const packet=bytes(block.length-1,...block);
        await step(link, bytes(0x31,0xce));
        await step(link, bytes(...addr,xor(addr)));
        await step(link, bytes(...packet,xor(packet)),ack,15000);
        sent+=block.length;
        if (sent===total || (sent&4095)===0) report('Installeren',sent/total);
      }
    }
    report('Herstart aanvragen',1);
  } catch (e) { e.erased = erased; throw e; }
  // Every block was acknowledged. USB may disappear before this is answered.
  try { await link.write(bytes(0x21,0xde)); await link.read(1,3000); } catch {}
}
export async function writePair(link, data, program, report = () => {}, pause = wait) {
  if (!validPair(data, program)) throw new Error('Bestandsformaat klopt niet.');
  report('Module identificeren', 0);
  await identify(link);
  await writeIdentified(link, data, program, report, pause);
}
export class BrowserLink {
  constructor(port){this.port=port;this.buffer=[];this.closed=false;this.notify=null;}
  static async open(port){
    const link=new BrowserLink(port);
    await port.open({baudRate:115200,bufferSize:4096});
    try{
      link.reader=port.readable.getReader();link.writer=port.writable.getWriter();
      link.pump=link.receive();
      return link;
    } catch(e){await link.close();throw e;}
  }
  async receive(){
    try{
      while(!this.closed){
        const {value,done}=await this.reader.read();
        if(done)break;
        this.buffer.push(...value);this.notify?.();
      }
    } catch{} finally {this.closed=true;this.notify?.();}
  }
  async write(data){
    if(this.closed)throw new Error('De USB-verbinding is verbroken.');
    let timer;
    const late=new Promise((_,no)=>{timer=setTimeout(()=>no(new Error('De module neemt niets meer aan.')),10000);});
    try{await Promise.race([this.writer.write(data),late]);}finally{clearTimeout(timer);}
  }
  async read(n,ms){
    if(this.buffer.length<n&&!this.closed){
      await new Promise(resolve=>{
        const finish=()=>{clearTimeout(timer);this.notify=null;resolve();};
        const timer=setTimeout(finish,ms);
        this.notify=()=>{if(this.buffer.length>=n||this.closed)finish();};
      });
    }
    return Uint8Array.from(this.buffer.splice(0,n));
  }
  async close(){
    this.closed=true;
    try{await this.reader?.cancel();}catch{}
    await this.pump;
    try{this.reader?.releaseLock();}catch{}
    try{this.writer?.releaseLock();}catch{}
    try{await this.port.close();}catch{}
  }
}
