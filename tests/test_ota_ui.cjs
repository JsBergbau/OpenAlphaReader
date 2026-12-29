// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
// Run the actual browser OTA controller against a mock HTTP server. No Pico needed.
const fs=require('fs'),assert=require('assert'),path=require('path');
const src=fs.readFileSync(path.join(__dirname,'../OpenAlphaReader/web.h'),'utf8');
const code=src.slice(src.indexOf('// Update in bounded'),src.indexOf('refresh();setInterval'));
const data=Buffer.alloc(4096*2+37,73);const elements={upload:{},otacancel:{},progress:{},otainfo:{},file:{files:[{name:'test.bin',arrayBuffer:async()=>data.buffer.slice(data.byteOffset,data.byteOffset+data.byteLength)}]}};
const old={boot_id:8,slot:0,layout_ok:true,boot_confirmed:true,firmware:'1.0.0'};
let nstate=0,received=0,cancelled=false,lost=false,finished=false,shown=null,notes=[],calls=[];
const status=()=>({active:!finished&&!cancelled,phase:'ready',size:data.length,target_slot:1,received,min_heap:50000,heap_free:51000});
function result(body){return {ok:true,status:200,json:async()=>body};}
const fetch=async (url,opts)=>{
 calls.push(url);
 if(url==='/api/state'){nstate++;return result(nstate===1?old:{...old,boot_id:9,slot:1,firmware:'1.0.1'});}
 if(url==='/api/config')return result({token:'fresh-token'});
 if(url==='/api/update/start'){assert.equal(opts.body.get('token'),'fresh-token');assert.equal(+opts.body.get('size'),data.length);return result({session:'xyz',block_size:4096,ota:status()});}
 if(url==='/api/update/chunk'){
  assert.equal(opts.headers['X-OAR-Token'],'fresh-token');assert.equal(opts.headers['X-OAR-Session'],'xyz');assert.equal(+opts.headers['X-OAR-Offset'],received);assert(opts.body.length<=4096);assert(Buffer.from(opts.body).equals(data.subarray(received,received+opts.body.length)));
  received+=opts.body.length;
  if(!lost){lost=true;throw Error('response lost after successful write');}
  return result(status());
 }
 if(url==='/api/update/status')return result(status());
 if(url==='/api/update/finish'){assert.equal(received,data.length);assert.equal(opts.body.get('session'),'xyz');finished=true;return result({ok:true,reboot:true});}
 if(url==='/api/update/cancel'){cancelled=true;return result({ok:true});}
 throw Error('unexpected path '+url);
};
const run=new Function('$','fetch','note','display','refresh','confirm','t','fmt','setTimeout','clearTimeout',`let busy=false,config=null;${code}\nreturn $('upload').onclick()`);
(async()=>{await run(id=>elements[id],fetch,s=>notes.push(s),s=>shown=s,()=>{},()=>true,s=>s,x=>String(x),(fn,ms)=>setTimeout(fn,ms<=1200?2:ms),clearTimeout);
 assert(finished&&!cancelled&&lost);assert.equal(received,data.length);assert.equal(calls.filter(s=>s==='/api/update/chunk').length,3);assert.equal(calls.filter(s=>s==='/api/update/status').length,1);assert.equal(shown.slot,1);assert.equal(shown.firmware,'1.0.1');assert.equal(elements.progress.value,100);assert.equal(elements.upload.disabled,false);
 console.log('PASS: mocked browser OTA flow, lost acknowledgement recovered by GET, no duplicate write, final short block, confirmed new boot and slot');
})().catch(err=>{console.error(err);process.exit(1)});
