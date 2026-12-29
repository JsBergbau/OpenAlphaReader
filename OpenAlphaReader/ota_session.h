// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace oar {
constexpr size_t OTA_BLOCK=4096;
// CRC32 (IEEE) detects corruption during transport, not malicious modification.
// Boot-ROM separately checks the SHA-256 sealed image when starting it.
inline uint32_t crc32_step(uint32_t state,const uint8_t* data,size_t n){
    while(n--){state^=*data++;for(unsigned b=0;b<8;++b)
        state=(state>>1)^(0xedb88320u & (0u-(state&1u)));}
    return state;
}
inline uint32_t crc32(const uint8_t* data,size_t n){return ~crc32_step(~0u,data,n);}
inline bool ota_header_valid(const uint8_t* b){
    uint32_t sp,pc;memcpy(&sp,b,4);memcpy(&pc,b+4,4);
    if(sp<0x20000000u||sp>0x20082000u||pc<0x10000001u||pc>=0x10200000u||!(pc&1))return false;
    for(size_t i=0;i<OTA_BLOCK-7;i+=4)
        if(b[i]==0xd3&&b[i+1]==0xde&&b[i+2]==0xff&&b[i+3]==0xff&&
           b[i+4]==0x42&&b[i+5]==1&&b[i+6]==0x21&&b[i+7]==0x90)return true;
    return false;
}
enum class OtaResult { Ok, Duplicate, Inactive, Offset, Length, Crc, Header, Marker, Flash, Incomplete };
struct OtaSession {
    alignas(4) uint8_t first[OTA_BLOCK];
    uint32_t target=0,total=0,written=0,expected_crc=0,running_crc=~0u,last_crc=0,last_len=0;
    size_t marker_pos=0;
    bool marker_seen=false,active=false,committed=false,invalidated=false;
    void begin(uint32_t dest,uint32_t bytes,uint32_t checksum){
        target=dest;total=bytes;written=0;expected_crc=checksum;running_crc=~0u;last_crc=last_len=0;
        marker_pos=0;marker_seen=committed=invalidated=false;active=bytes>=OTA_BLOCK;
    }
    void cancel(){active=false;}
    bool is_duplicate(uint32_t offset,uint32_t size,uint32_t check)const{
        return written>=last_len&&last_len&&offset==written-last_len&&size==last_len&&check==last_crc;
    }
    // data points to a full OTA_BLOCK buffer: actual data in [0,n), padding set below.
    // Writer is given a physical offset relative to target; first header stays invalid
    // until finish. No live image or configuration sector is ever written.
    template<class Writer> OtaResult push(uint32_t offset,uint8_t*data,size_t n,uint32_t block_crc,
                                          const char* marker,Writer write){
        if(!active)return OtaResult::Inactive;
        if(!n||n>OTA_BLOCK)return OtaResult::Length;
        if(crc32(data,n)!=block_crc)return OtaResult::Crc;
        // A retransmitted last acknowledged block has no flash side effects.
        if(is_duplicate(offset,n,block_crc))return OtaResult::Duplicate;
        if(offset!=written||offset%OTA_BLOCK||offset>=total)return OtaResult::Offset;
        if(n!=(total-offset<OTA_BLOCK?total-offset:OTA_BLOCK))return OtaResult::Length;
        if(!offset&&!ota_header_valid(data))return OtaResult::Header;
        const uint32_t next_crc=crc32_step(running_crc,data,n);
        // Accumulate marker across HTTP/sector boundaries; initial character
        // is the only possible proper prefix of this particular marker.
        for(size_t i=0;i<n&&!marker_seen;++i){
            const char ch=char(data[i]);
            if(ch==marker[marker_pos])++marker_pos;
            else marker_pos=(ch==marker[0])?1:0;
            if(!marker[marker_pos])marker_seen=true;
        }
        if(!offset){
            memcpy(first,data,OTA_BLOCK);
            memset(data,0xff,OTA_BLOCK);
            if(!write(0,data,true)){active=false;return OtaResult::Flash;}
            invalidated=true;
        }else{
            memset(data+n,0xff,OTA_BLOCK-n);
            if(!write(offset,data,false)){active=false;return OtaResult::Flash;}
        }
        running_crc=next_crc;written+=n;last_len=n;last_crc=block_crc;
        return OtaResult::Ok;
    }
    template<class Writer> OtaResult finish(Writer write){
        if(committed)return OtaResult::Ok;
        if(!active)return OtaResult::Inactive;
        if(written!=total||!invalidated)return OtaResult::Incomplete;
        if(!marker_seen){active=false;return OtaResult::Marker;}
        if(~running_crc!=expected_crc){active=false;return OtaResult::Crc;}
        if(!ota_header_valid(first)){active=false;return OtaResult::Header;}
        if(!write(0,first,false)){active=false;return OtaResult::Flash;}
        committed=true;active=false;return OtaResult::Ok;
    }
};
}
