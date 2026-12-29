// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
const fs=require('fs'),assert=require('assert'),path=require('path');
const src=fs.readFileSync(path.join(__dirname,'../OpenAlphaReader/web.h'),'utf8');
const code=src.slice(src.indexOf('function needsHistory('),src.indexOf('document.querySelectorAll("nav button").forEach(b=>b.onclick=async()=>{',src.indexOf('function needsHistory(')));
const elements={range:{value:"900"},alert:{textContent:""}};
let next={boot_id:10,history_seq:1,history_now_s:100,history_restored:false},fail=false,n=0,draws=0;
const doc={hidden:false};const sample=[[90,1,10,1,1]];
const api=async(url,opts,headers)=>{
 if(url==="/api/state")return {...next};
 if(url.startsWith("/api/history")){
   ++n;if(fail)throw Error('network');
   headers(new Map([["X-OAR-Data-Points","1"],["X-OAR-History-Seq",String(next.history_seq)],["X-OAR-Boot-ID",String(next.boot_id)],["X-OAR-History-Next","200"]]));
   return sample;
 }
 throw Error(url);
};
const run=new Function('$','api','document','draw','t','note',`
 let config=null, view="overview", state=null, history=[], historyTotal=0, loading=false,busy=false,lastHistory=0,lastStateAt=0,historySeq=null,historyRange=null,historyNext=0;
 const display=s=>state=s; const loadConfig=async()=>{};
 ${code}
 return {refresh,getHistory:()=>history,setView:v=>view=v};
`)(id=>elements[id],api,doc,()=>++draws,s=>s,s=>elements.alert.textContent=s);
(async()=>{
 fail=true;await run.refresh();assert.equal(n,1);assert.equal(run.getHistory().length,0);
 fail=false;await run.refresh();assert.equal(n,2);assert.equal(run.getHistory().length,1);
 await run.refresh();assert.equal(n,2); // unchanged
 next.history_seq=2;fail=true;await run.refresh();assert.equal(n,3);assert.equal(run.getHistory().length,1);
 fail=false;await run.refresh();assert.equal(n,4);
 elements.range.value="60";await run.refresh();assert.equal(n,5);
 next.history_now_s=201;await run.refresh();assert.equal(n,6);
 doc.hidden=true;next.history_seq=3;await run.refresh();assert.equal(n,6);
 doc.hidden=false;run.setView("system");await run.refresh();assert.equal(n,6);
 run.setView("overview");await run.refresh();assert.equal(n,7);
 next.boot_id=11;next.history_restored=true;fail=true;await run.refresh();assert.equal(run.getHistory().length,1);
 next.boot_id=12;next.history_restored=false;await run.refresh();assert.equal(run.getHistory().length,0);
 assert(draws>0);
 console.log('PASS: history retry, retained chart, no unchanged/hidden/offscreen fetch, time range expiration, restart behavior');
})().catch(e=>{console.error(e);process.exit(1)});
