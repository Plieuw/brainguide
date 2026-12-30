// SPDX-License-Identifier: GPL-3.0-only
// The install pages. tools/build_install_page.py puts this, the modules it
// imports and the firmware into one file, which also works from the disk.
import {matches,validPair} from '../installer/checks.mjs';
import {BrowserLink,identify,writeIdentified,usbFilter} from '../installer/transport.mjs';
import {looksLikeProgram} from '../installer/record.mjs';
const $=id=>document.getElementById(id);
let firmware=null,stock=null,link=null,busy=false,picks=0;
const again='Rack uit, beide knoppen ingedrukt houden, rack aan, en opnieuw verbinden.';
const note=text=>{$('log').textContent+=new Date().toTimeString().slice(0,8)+'  '+text+'\n';};
function say(title,message='',kind=''){
  $('status').textContent=title;$('status').dataset.kind=kind;$('message').textContent=message;
}
const connected=()=>!!link&&!link.closed;
function refresh(){
  const free=!busy&&!!firmware;
  $('connect').disabled=!free||connected();
  $('install').disabled=!free||!connected()||!$('agree').checked;
  $('restore').disabled=!free||!connected()||!stock;
  $('agree').disabled=busy;$('stock').disabled=busy;
}
const unpack=id=>Uint8Array.from(atob($(id).textContent),c=>c.charCodeAt(0));
async function load(){
  note(release.version+', '+navigator.userAgent);
  if(!navigator.serial||!window.isSecureContext||!crypto.subtle){
    say('Deze browser kan niet bij de module','Open dit bestand in Chrome of Edge op een computer. Telefoon, Safari en Firefox werken niet.','bad');return;
  }
  try{
    const data=unpack('data'),program=unpack('program');
    if(!await matches(data,release.data)||!await matches(program,release.program)||!validPair(data,program)||!looksLikeProgram(program))
      throw new Error('Het bestand is beschadigd. Download het opnieuw.');
    firmware={data,program};
    say('Klaar om te verbinden','De firmware in deze pagina is gecontroleerd.');note('firmware gecontroleerd');
  }catch(e){say('Firmware klopt niet',e.message,'bad');note(e.message);}
  refresh();
}
async function drop(){const old=link;link=null;await old?.close();}
async function connect(){
  let port;
  try{port=await navigator.serial.requestPort({filters:[usbFilter]});}
  catch{say('Geen module gekozen','Was de lijst leeg? Dan staat de module niet in updatemodus, of de kabel geeft alleen stroom.');note('geen module gekozen');return;}
  busy=true;refresh();say('Verbinden…');
  try{
    await drop();
    const fresh=await BrowserLink.open(port);link=fresh;
    fresh.pump.then(()=>{if(link!==fresh||busy)return;note('verbinding weg');say('De verbinding is weg','Er is niets gewist. '+again,'bad');void drop().then(refresh);refresh();});
    await identify(fresh);
    note('module herkend');say('BRAINS gevonden','Er is nog niets gewist. Ga door met stap 3.','ok');
  }catch(e){note('verbinden: '+e.message);await drop();say('Verbinden lukt niet',e.message+' Er is niets gewist. '+again,'bad');}
  finally{busy=false;refresh();}
}
async function run(image,name,after){
  if(busy||!connected())return;
  busy=true;refresh();let lock=null,shown='';
  const guard=e=>{e.preventDefault();e.returnValue='';};
  window.addEventListener('beforeunload',guard);
  $('progress').value=0;$('progress').hidden=false;note(name+': begonnen');
  try{
    try{lock=await navigator.wakeLock?.request('screen');}catch{}
    await writeIdentified(link,image.data,image.program,(text,value)=>{
      const line=text==='Installeren'?text+': '+Math.floor(value*100)+'%':text;
      if(line===shown)return;
      shown=line;$('progress').value=value;say(line,'Laat kabel en stroom met rust.');
      if(!text.startsWith('Wachten')&&(text!=='Installeren'||Math.floor(value*100)%10===0))note(line);
    });
    note(name+': klaar');say('Klaar',after,'ok');
  }catch(e){
    note(name+' gestopt bij "'+shown+'": '+e.message);
    say('Gestopt',e.message+(e.erased?' De module heeft nu misschien geen werkende firmware. De loader is er nog. ':' Er is niets gewist. ')+again,'bad');
  }finally{
    await drop();try{await lock?.release();}catch{}
    window.removeEventListener('beforeunload',guard);$('progress').hidden=true;busy=false;refresh();
  }
}
async function pick(){
  const mine=++picks,out=$('stockInfo'),files=Array.from($('stock').files);
  stock=null;refresh();
  const dataFile=files.find(f=>f.size===release.stockData.size),programFile=files.find(f=>f.size===release.program.size);
  if(files.length!==2||!dataFile||!programFile){out.textContent='Dit zijn niet de twee bestanden van 1.0.3.';return;}
  try{
    const [data,program]=await Promise.all([dataFile,programFile].map(async f=>new Uint8Array(await f.arrayBuffer())));
    const good=await matches(data,release.stockData);
    if(mine!==picks)return;
    if(!good)out.textContent='Het QSPI-bestand is niet dat van 1.0.3.';
    else if(!looksLikeProgram(program))out.textContent='Het INTFLASH-bestand is geen BRAINS-programma.';
    else{stock={data,program};out.textContent='QSPI is precies dat van 1.0.3. INTFLASH is een BRAINS-programma; of het precies 1.0.3 is, kan ik niet nagaan.';}
  }catch(e){if(mine===picks)out.textContent='Lezen lukt niet: '+e.message;}
  if(mine===picks)refresh();
}
$('connect').addEventListener('click',connect);
$('agree').addEventListener('change',refresh);
$('stock').addEventListener('change',pick);
$('install').addEventListener('click',()=>run(firmware,release.version,release.version+' staat erop en de module start opnieuw. Ga naar stap 4.'));
$('restore').addEventListener('click',()=>run(stock,'origineel','De originele bestanden staan erop en de module start opnieuw.'));
$('copy').addEventListener('click',async()=>{
  try{await navigator.clipboard.writeText($('log').textContent);$('copy').textContent='Gekopieerd';}
  catch{getSelection().selectAllChildren($('log'));}
});
load();
