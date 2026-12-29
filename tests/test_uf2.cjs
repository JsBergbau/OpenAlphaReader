// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
// Optional Node.js >=20 test of the actual web UI converter against the build.
const fs=require("fs"), assert=require("assert"), path=require("path");
const root=path.join(__dirname,"..");
const s=fs.readFileSync(path.join(root,"OpenAlphaReader/web.h"),"utf8");
const body=s.match(/async function uf2ToBin\(f\)\{.*?\n\}/s)[0];
const uf2ToBin=new Function("t",body+"; return uf2ToBin")(s=>s);
const read=n=>fs.readFileSync(path.join(root,"firmware",n));
(async()=>{
    const f=new File([read("OpenAlphaReader.uf2")],"OpenAlphaReader.uf2");
    const result=Buffer.from(await (await uf2ToBin(f)).arrayBuffer());
    const bin=read("OpenAlphaReader.bin");
    assert(result.subarray(0,bin.length).equals(bin));
    assert(result.length-bin.length<256);
    assert(result.subarray(bin.length).every(x=>x===0));
    console.log("PASS: UF2 unpacker produces compiled BIN, with only final zero padding");
    await assert.rejects(uf2ToBin(new File([read("PartitionTable.uf2")],"PartitionTable.uf2")));
    console.log("PASS: partition table is rejected by web unpacker");
})().catch(err=>{console.error(err);process.exit(1)});
