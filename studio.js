function openPanel(id){
 quickLoginDemo();
 activateNavSection(id);
}
const q=s=>document.querySelector(s);
q('#sections').onclick=()=>{
 q('#sections').classList.remove('expanded');
 q('.menu-switch').setAttribute('aria-expanded','false');
};
const figure=q('.module');
figure.onpointermove=e=>{
 if(e.pointerType!=='mouse')return;
 const rect=figure.getBoundingClientRect();
 figure.style.setProperty('--ry',((e.clientX-rect.left)/rect.width-.5)*12+'deg');
 figure.style.setProperty('--rx',(.5-(e.clientY-rect.top)/rect.height)*10+'deg');
};
figure.onpointerleave=()=>{figure.style.removeProperty('--rx');figure.style.removeProperty('--ry')};
let feature=0;
const parts=['Modul baterai','Sel silinder','Konektor daya'];
const locations=['50% 50%','34% 38%','85% 72%'];
q('.module button').onclick=()=>{
 feature=(feature+1)%parts.length;
 q('.module figcaption span').textContent='0'+(feature+1)+' / 03';
 q('.module figcaption span').nextSibling.textContent=' '+parts[feature]+' ';
 const img=q('.module img');
 img.style.transformOrigin=locations[feature];
 img.style.scale=feature?'1.25':'1';
};
q('.landing-sim-modes').addEventListener('click',()=>{
 q('#mode-read').textContent={discharge:'Pelepasan daya',charge:'Pengisian cepat',regen:'Pengereman',idle:'Siaga'}[landingSim.mode];
 for(const el of document.querySelectorAll('[data-read]'))el.textContent=q('#sim-mini-'+el.dataset.read).textContent;
});
document.addEventListener('keydown',e=>{
 if(e.key==='Escape' && q('#ai-copilot-drawer').classList.contains('open')){
  toggleAiCopilotDrawer();q('#ai-copilot-fab').focus();
 }
});

// Local, bounded telemetry journal. Only sample a visible dashboard.
(()=>{
 const status=q('#archive-status'), filter=q('#archive-filter'), dashboard=q('#view-dashboard');
 const source=()=>state.hardwareSource==='demo_wifi'?'Demo Wi-Fi':state.hardwareConnected && state.hardwareSource!=='virtual_sim'?'Perangkat':'Simulasi';
 const limit=1000, size=10;
 let db,page=0,records=[];
 function failure(){status.textContent='Penyimpanan lokal tidak tersedia. Izinkan penyimpanan situs di browser ini.'}
 function read(){
  if(!db)return;
  const request=db.transaction('samples').objectStore('samples').getAll();
  request.onerror=failure;
  request.onsuccess=()=>{
   records=request.result.reverse().filter(r=>!filter.value||r.source===filter.value);
   const total=Math.max(1,Math.ceil(records.length/size));
   page=Math.min(Math.max(page,0),total-1);
   status.textContent=records.length+' rekaman di browser ini. Dasbor aktif menyimpan sampel setiap 10 detik hingga 1.000 rekaman terbaru.';
   q('#archive-body').replaceChildren();
   for(const r of records.slice(page*size,(page+1)*size)){
    const row=q('#archive-body').insertRow();
    for(const v of [new Date(r.time).toLocaleString('id-ID'),r.source,...r.values])row.insertCell().textContent=v;
   }
   q('#archive-page').textContent=(page+1)+' / '+total;
   q('#archive-prev').disabled=!page;
   q('#archive-next').disabled=page+1>=total;
   q('#archive-export').disabled=!records.length;
  };
 }
 function sample(){
  if(!db||!state.isLive||document.hidden||!dashboard.classList.contains('active-view'))return;
  const values=[state.voltage,state.current,state.temp,state.soc,state.soh];
  if(!values.every(Number.isFinite))return;
  const tx=db.transaction('samples','readwrite'),store=tx.objectStore('samples');
  store.put({time:Date.now(),source:source(),values:values.map(v=>+v.toFixed(2))});
  const keys=store.getAllKeys();
  keys.onsuccess=()=>{if(keys.result.length>limit)store.delete(IDBKeyRange.upperBound(keys.result[keys.result.length-limit-1]))};
  tx.oncomplete=()=>{if(!page||!records.length)read()};
  tx.onabort=failure;
 }
 q('#archive-filter').onchange=()=>{page=0;read()};
 q('#archive-refresh').onclick=()=>{page=0;read()};
 q('#archive-prev').onclick=()=>{page--;read()};
 q('#archive-next').onclick=()=>{page++;read()};
 q('#archive-clear').onclick=()=>{
  if(!db||!confirm('Hapus semua riwayat Ecobat dari browser ini?'))return;
  const tx=db.transaction('samples','readwrite');tx.objectStore('samples').clear();tx.oncomplete=read;
 };
 q('#archive-export').onclick=()=>{
  const csv=['UTC,Source,V,A,C,SoC,SoH',...records.map(r=>[new Date(r.time).toISOString(),r.source,...r.values].join(','))].join('\r\n');
  const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([csv],{type:'text/csv'}));a.download='ecobat-history.csv';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
 };
 setInterval(()=>{q('#source-label').textContent=source().toUpperCase()},1000);
 try{
  const open=indexedDB.open('ecobat-journal',1);
  open.onupgradeneeded=()=>open.result.createObjectStore('samples',{keyPath:'time'});
  open.onerror=failure;
  open.onsuccess=()=>{
   db=open.result;read();sample();
   new MutationObserver(()=>{if(dashboard.classList.contains('active-view'))sample()}).observe(dashboard,{attributes:true,attributeFilter:['class']});
   setInterval(sample,10000);
  };
 }catch{failure()}
})();