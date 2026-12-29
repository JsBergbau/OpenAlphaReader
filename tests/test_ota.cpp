// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/ota_session.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <fstream>
#include <iterator>
#include <algorithm>
using namespace oar;
constexpr auto marker="OpenAlphaReader-RP2350-PICO2W-ARM-AB-v2";
int main(int argc,char**argv){
    const uint8_t test[]="123456789"; assert(crc32(test,9)==0xcbf43926u);
    std::vector<uint8_t> image(OTA_BLOCK*2+37,0x55);
    uint32_t sp=0x20080000,pc=0x10000101;memcpy(image.data(),&sp,4);memcpy(image.data()+4,&pc,4);
    const uint8_t hdr[]={0xd3,0xde,0xff,0xff,0x42,1,0x21,0x90};memcpy(image.data()+256,hdr,sizeof hdr);
    memcpy(image.data()+OTA_BLOCK-3,marker,strlen(marker)); // boundary crossing
    auto total_crc=crc32(image.data(),image.size());
    OtaSession s;std::vector<uint8_t> flash(OTA_BLOCK*3,0xab);std::vector<uint32_t> writes;
    bool fail=false;
    auto writer=[&](uint32_t off,const uint8_t*p,bool invalid){assert(off%OTA_BLOCK==0&&off+OTA_BLOCK<=flash.size());
        if(fail)return false;
        if(invalid)assert(off==0&&std::all_of(p,p+OTA_BLOCK,[](uint8_t b){return b==0xff;}));
        writes.push_back(off);memcpy(flash.data()+off,p,OTA_BLOCK);return true;};
    auto push=[&](uint32_t off,bool bad_crc=false){uint8_t block[OTA_BLOCK];auto n=std::min<size_t>(OTA_BLOCK,image.size()-off);memcpy(block,image.data()+off,n);return s.push(off,block,n,crc32(block,n)^uint32_t(bad_crc),marker,writer);};
    s.begin(0x1ff000,image.size(),total_crc);
    assert(push(OTA_BLOCK)==OtaResult::Offset&&writes.empty());
    assert(push(0,true)==OtaResult::Crc&&writes.empty());
    image[0]=0xff;image[3]=0;assert(push(0)==OtaResult::Header&&writes.empty());memcpy(image.data(),&sp,4);
    assert(push(0)==OtaResult::Ok&&s.written==OTA_BLOCK&&writes.size()==1&&flash[0]==0xff);
    assert(push(0)==OtaResult::Duplicate&&writes.size()==1);
    assert(s.finish(writer)==OtaResult::Incomplete&&s.active);
    assert(push(OTA_BLOCK)==OtaResult::Ok&&s.marker_seen);
    assert(push(OTA_BLOCK)==OtaResult::Duplicate&&writes.size()==2);
    assert(push(2*OTA_BLOCK)==OtaResult::Ok&&s.written==image.size()&&flash[0]==0xff);
    assert(s.finish(writer)==OtaResult::Ok&&s.committed&&!s.active);
    assert((writes==std::vector<uint32_t>{0,OTA_BLOCK,2*OTA_BLOCK,0}));
    assert(std::equal(image.begin(),image.end(),flash.begin()));assert(std::all_of(flash.begin()+image.size(),flash.end(),[](auto b){return b==255;}));
    s.begin(0x1ff000,image.size(),total_crc^1);writes.clear();assert(push(0)==OtaResult::Ok);assert(push(OTA_BLOCK)==OtaResult::Ok);assert(push(2*OTA_BLOCK)==OtaResult::Ok);assert(s.finish(writer)==OtaResult::Crc&&flash[0]==255&&!s.active);
    s.begin(0x1ff000,image.size(),total_crc);assert(push(0)==OtaResult::Ok);fail=true;assert(push(OTA_BLOCK)==OtaResult::Flash&&!s.active&&flash[0]==255);fail=false;
    s.begin(0x1ff000,image.size(),total_crc);assert(push(0)==OtaResult::Ok);s.cancel();assert(push(OTA_BLOCK)==OtaResult::Inactive&&flash[0]==255);
    auto backup=image;memset(image.data()+OTA_BLOCK-3,0,strlen(marker));s.begin(0x1ff000,image.size(),crc32(image.data(),image.size()));assert(push(0)==OtaResult::Ok);assert(push(OTA_BLOCK)==OtaResult::Ok);assert(push(2*OTA_BLOCK)==OtaResult::Ok);assert(s.finish(writer)==OtaResult::Marker&&!s.active&&flash[0]==255);
    // Test the actual sealed output with exactly the same processing class.
    if(argc>1){std::ifstream f(argv[1],std::ios::binary);assert(f);image.assign(std::istreambuf_iterator<char>(f),{});assert(image.size()>=OTA_BLOCK);flash.assign((image.size()+OTA_BLOCK-1)/OTA_BLOCK*OTA_BLOCK,0xab);writes.clear();s.begin(0x1ff000,image.size(),crc32(image.data(),image.size()));for(uint32_t off=0;off<image.size();off+=OTA_BLOCK)assert(push(off)==OtaResult::Ok);assert(s.finish(writer)==OtaResult::Ok&&s.committed);assert(std::equal(image.begin(),image.end(),flash.begin()));printf("PASS: actual sealed BIN (%zu bytes) transferred through OTA session and reconstructed exactly\n",image.size());}
    puts("PASS: OTA CRC32, block order and retry, cross-block marker, invalid image rejection, header-last commit, incomplete/cancelled update, write error, final padding");
}
