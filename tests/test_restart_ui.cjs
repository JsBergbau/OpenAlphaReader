// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
const fs=require('fs'),assert=require('assert'),path=require('path');
const src=fs.readFileSync(path.join(__dirname,'../OpenAlphaReader/web.h'),'utf8');
const body=src.match(/async function freshConfig\(\)\{.*?\}\n/s)[0];
let latest={boot_id:8,token:'new'},applied=null;
const run=new Function('api','t','apply','initial',`let config=initial;const applyConfig=c=>{config=c;apply(c)};${body};return freshConfig`);
(async()=>{
 let f=run(async()=>latest,s=>s,c=>applied=c,{boot_id:7,token:'old'});
 await assert.rejects(f(),/neu gestartet/);assert.deepEqual(applied,latest);
 assert.equal((await f()).token,'new');
 f=run(async()=>latest,s=>s,c=>applied=c,{boot_id:8,token:'old'});assert.equal((await f()).token,'new');
 assert(src.includes('state.boot_id!==next.boot_id'));assert(src.includes('if(!next.history_restored){history=[];historyTotal=0;}'));
 assert(src.includes('const current=await freshConfig();p.set("token",current.token)'));
 console.log('PASS: stale boot/token detected and form reloaded; no automatic configuration POST replay');
})().catch(e=>{console.error(e);process.exit(1)});
