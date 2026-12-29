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
export async function writePair(link, data, program, report = () => {}, pause = wait) {
  if (!validPair(data, program)) throw new Error('Bestandsformaat klopt niet.');
  const ack = bytes(0x79);
  async function step(message, expected = ack, timeout = 5000) {
    await link.write(message);
    const reply = await link.read(expected.length, timeout);
    if (!eq(reply, expected)) throw new Error('Onverwacht antwoord van de BRAINS-loader.');
  }
  report('Module identificeren', 0);
  await step(bytes(0xaa,0x55), bytes(0x79,0x0e,...new TextEncoder().encode('BE_P0E6H_BOOT8'),0x79));
  await step(bytes(0x7f));
  await step(bytes(0x02,0xfd), bytes(0x79,1,4,0x21,0x79));
  report('Geheugen voorbereiden', 0);
  await step(bytes(0x44,0xbb));
  await step(bytes(0xff,0xff,0), ack, 40000);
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
      await step(bytes(0x31,0xce));
      await step(bytes(...addr,xor(addr)));
      await step(bytes(...packet,xor(packet)),ack,15000);
      sent+=block.length;
      if (sent===total || (sent&4095)===0) report('Installeren',sent/total);
    }
  }
  report('Herstart aanvragen',1);
  // USB may disappear immediately on restart, after all blocks were acknowledged.
  await link.write(bytes(0x21,0xde));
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
  async write(data){await this.writer.write(data);}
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
