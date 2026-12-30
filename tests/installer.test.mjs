import {test} from 'node:test';
import assert from 'node:assert/strict';
import {ready,validPair,matches} from '../docs/installer/checks.mjs';
import {identify,writeIdentified,writePair} from '../docs/installer/transport.mjs';
import {decode,looksLikeProgram} from '../docs/installer/record.mjs';
import {webcrypto} from 'node:crypto';
import {readFileSync} from 'node:fs';
if(!globalThis.crypto)globalThis.crypto=webcrypto;
const manifest=JSON.parse(readFileSync(new URL('../docs/installer/release.json',import.meta.url)));
test('current release blocks both web writes even with every UI control satisfied',()=>{
  assert.equal(manifest.installApproved,false);
  assert.equal(manifest.stock.program.sha256,null);
  assert.deepEqual(ready(manifest,true,true,true,true,false),{install:false,restore:false});
});
test('gates require verified backup, explicit approval, browser, consent and non-busy state',()=>{
  const approved={installApproved:true,stock:{data:{sha256:'a'.repeat(64)},program:{sha256:'b'.repeat(64)}}};
  assert.deepEqual(ready(approved,true,true,true,true,false),{restore:true,install:true});
  assert.equal(ready(approved,false,true,true,true,false).install,false);
  assert.equal(ready(approved,true,false,true,true,false).install,false);
  assert.equal(ready(approved,true,true,false,true,false).restore,false);
  assert.equal(ready(approved,true,true,true,false,false).install,false);
  assert.equal(ready(approved,true,true,true,true,true).restore,false);
  assert.equal(ready({...approved,installApproved:false},true,true,true,true,false).install,false);
});
test('sha256 and length are both required',async()=>{
  const x=new TextEncoder().encode('abc');
  const hash='ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad';
  assert.equal(await matches(x,{size:3,sha256:hash}),true);
  assert.equal(await matches(x,{size:4,sha256:hash}),false);
  assert.equal(await matches(x,{size:3,sha256:null}),false);
});
test('invalid file size and invalid device identification stop before erasure',async()=>{
  const messages=[];
  const link={write:async b=>messages.push([...b]),read:async()=>new Uint8Array([0])};
  assert.equal(validPair(new Uint8Array(32),new Uint8Array(262208)),true);
  await assert.rejects(writePair(link,new Uint8Array(1),new Uint8Array(262208)));
  assert.equal(messages.length,0);
  await assert.rejects(writePair(link,new Uint8Array(32),new Uint8Array(262208)));
  assert.deepEqual(messages,[[0xaa,0x55]]);
});
test('mocked loader acknowledges both fixed ranges and start; no other writes',async()=>{
  let sends=0,addresses=[],command=null,stage=0;
  const ack=Uint8Array.of(0x79);
  const link={
    write:async x=>{
      sends++;
      if(sends<=5)return;
      if(x.length===2&&x[0]===0x21){assert.equal(stage,0);command='start';return;}
      if(stage===0){assert.deepEqual([...x],[0x31,0xce]);stage=1;}
      else if(stage===1){
        const v=new DataView(x.buffer,x.byteOffset,x.byteLength);addresses.push(v.getUint32(0));
        assert.equal(x[4],x[0]^x[1]^x[2]^x[3]);stage=2;
      }else{
        assert.equal(x.length,x[0]+3);
        assert.equal(x.at(-1),x.slice(0,-1).reduce((a,b)=>a^b,0));stage=0;
      }
    },
    read:async()=>sends===1?Uint8Array.of(0x79,0x0e,...new TextEncoder().encode('BE_P0E6H_BOOT8'),0x79):
      sends===3?Uint8Array.of(0x79,1,4,0x21,0x79):ack
  };
  await writePair(link,new Uint8Array(32),new Uint8Array(262208),()=>{},async()=>{});
  assert.equal(addresses[0],0x90040000);
  assert.equal(addresses[1],0x24000000);
  assert.equal(addresses.at(-1),0x24000000+262208-32);
  assert.equal(addresses.length,1+262208/32);
  assert.equal(command,'start');
});
test('the test tone page: a connection alone erases nothing, and errors say whether it did',async()=>{
  const sent=[];let n=0;
  const replies=[Uint8Array.of(0x79,0x0e,...new TextEncoder().encode('BE_P0E6H_BOOT8'),0x79),Uint8Array.of(0x79),Uint8Array.of(0x79,1,4,0x21,0x79),
    Uint8Array.of(0x79),Uint8Array.of(0x79),new Uint8Array(0)];
  const link={write:async b=>{sent.push([...b]);},read:async()=>replies[n++]};
  await identify(link);
  assert.deepEqual(sent,[[0xaa,0x55],[0x7f],[0x02,0xfd]]);
  await assert.rejects(writeIdentified(link,new Uint8Array(32),new Uint8Array(262208),()=>{},async()=>{}),e=>e.erased===true);
  await assert.rejects(writeIdentified({write:async()=>{},read:async()=>Uint8Array.of(0x1f)},new Uint8Array(32),new Uint8Array(262208)),e=>e.erased===false&&/1f/.test(e.message));
});
test('a program record is told from other files of the same length',()=>{
  // Header and vectors, encoded with tools/brains_codec.py.
  const record=new Uint8Array(262208);record.set(Buffer.from('712ad057360b883d6551cd0e1017cad6aade9a9f41b2f2ad','hex'));
  assert.equal(looksLikeProgram(record),true);
  assert.deepEqual([...decode(record,24)],[...Buffer.from('0020010034120000acefacef000000000000072495020024','hex')]);
  record[8]^=1;assert.equal(looksLikeProgram(record),false);
  assert.equal(looksLikeProgram(new Uint8Array(262208)),false);
  assert.equal(looksLikeProgram(new Uint8Array(5)),false);
});
