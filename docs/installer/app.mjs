// SPDX-License-Identifier: GPL-3.0-only
import {digest,matches,ready,validPair} from './checks.mjs';
import {BrowserLink,writePair,usbFilter} from './transport.mjs';
const $=id=>document.getElementById(id);
let manifest=null, stock=null, firmware=null, busy=false, selection=0;
const support=Boolean(navigator.serial&&window.isSecureContext&&crypto.subtle);
function status(title,message,kind=''){
  $('status').textContent=title;$('status').dataset.kind=kind;$('message').textContent=message;
}
function state(){return ready(manifest,!!stock,!!firmware,support,$('agree').checked,busy);}
function refresh(){
  const s=state();
  $('agree').disabled=busy||!firmware||!manifest?.installApproved||!stock||!support;
  $('install').disabled=!s.install;$('restore').disabled=!s.restore;$('stockFiles').disabled=busy;
}
async function load(){
  try{
    const response=await fetch('installer/release.json',{cache:'no-store'});
    if(!response.ok)throw new Error('Release-informatie ontbreekt.');
    manifest=await response.json();
    if(manifest.firmware){
      const loadFile=async entry=>{
        if(!/^BrainGuide_[A-Za-z0-9_.-]+\.bin$/.test(entry.file))throw new Error('Ongeldige bestandsnaam.');
        const response=await fetch('firmware/'+entry.file);
        if(!response.ok)throw new Error('Firmwarebestand ontbreekt.');
        const value=new Uint8Array(await response.arrayBuffer());
        if(!await matches(value,entry))throw new Error('Firmwarecontrole mislukt.');
        return value;
      };
      const [data,program]=await Promise.all([loadFile(manifest.firmware.data),loadFile(manifest.firmware.program)]);
      if(!validPair(data,program))throw new Error('Ongeldig firmwarepaar.');
      firmware={data,program};
      $('previewLink').style.display='inline-block';
    }
    if(!manifest.installApproved||!manifest.stock?.program?.sha256){
      status('Wacht op herstelbestand','De '+manifest.version+'-testbuild is gebouwd. De originele 1.0.3-programmafirmware is nog niet bevestigd; installeren is daarom vergrendeld.');
    } else if(!support){
      status('Browser niet geschikt','Open de pagina in Chrome of Edge op een computer.','bad');
    } else if(!firmware){
      status('Geen firmware gepubliceerd','Er is nog geen gecontroleerde build beschikbaar.');
    } else status('Build gecontroleerd','Selecteer eerst de originele herstelbestanden.');
  }catch(e){manifest=null;firmware=null;status('Niet beschikbaar',e.message,'bad');}
  finally{refresh();}
}
async function pick(){
  const id=++selection;stock=null;refresh();
  const files=Array.from($('stockFiles').files);
  const out=$('stockInfo');
  if(files.length!==2){out.textContent='Selecteer precies twee originele BIN-bestanden.';return;}
  if(!manifest){out.textContent='Release-informatie is nog niet beschikbaar.';return;}
  const dataFile=files.find(f=>f.size===manifest.stock.data.size);
  const programFile=files.find(f=>f.size===manifest.stock.program.size);
  if(!dataFile||!programFile){out.textContent='Geen bijpassend 1.0.3-bestandspaar.';return;}
  try{
    const [data,program]=await Promise.all([dataFile,programFile].map(async f=>new Uint8Array(await f.arrayBuffer())));
    if(id!==selection)return;
    const goodData=await matches(data,manifest.stock.data);
    const programHash=await digest(program);
    const goodProgram=await matches(program,manifest.stock.program);
    if(id!==selection)return;
    if(goodData&&goodProgram&&validPair(data,program)){
      stock={data,program};out.textContent='Beide originele bestanden gecontroleerd.';
      if(manifest.installApproved&&firmware&&support)status('Klaar voor installatie','Bevestig de melding en kies de BRAINS in de browser.','ok');
    }else{
      out.textContent=(goodData?'QSPI: correct. ':'QSPI: controle mislukt. ')+
        (manifest.stock.program.sha256?'Programma: komt niet overeen.':'Programma: geen geverifieerde referentie. SHA-256: '+programHash);
    }
  }catch(e){if(id===selection)out.textContent='Bestandscontrole mislukt: '+e.message;}
  finally{if(id===selection)refresh();}
}
async function run(kind){
  const flags=state();
  if(!flags[kind])return;
  const image=kind==='install'?firmware:stock;
  // Gate and snapshot the already-verified image before any serial request.
  busy=true;refresh();let link;
  const guard=e=>{e.preventDefault();e.returnValue='';};
  try{
    const port=await navigator.serial.requestPort({filters:[usbFilter]});
    window.addEventListener('beforeunload',guard);
    link=await BrowserLink.open(port);
    $('progress').hidden=false;
    await writePair(link,image.data,image.program,(text,value)=>{
      $('progress').value=value;status(text,'Houd de USB-verbinding en modulevoeding intact.');
    });
    status('Overdracht voltooid','Alle schrijfblokken bevestigd. Controleer of de module normaal opstart.','ok');
  }catch(e){status('Installatie gestopt',e.message+' Gebruik de originele herstelroute als de module niet opstart.','bad');}
  finally{
    await link?.close();window.removeEventListener('beforeunload',guard);
    $('progress').hidden=true;busy=false;refresh();
  }
}
$('stockFiles').addEventListener('change',pick);
$('agree').addEventListener('change',refresh);
$('install').addEventListener('click',()=>run('install'));
$('restore').addEventListener('click',()=>run('restore'));
$('windDemo')?.addEventListener('change',()=>{
  const player=$('windAudio');player.pause();player.src='demos/'+$('windDemo').value;
});
load();
