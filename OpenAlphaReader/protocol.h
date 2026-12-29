// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace oar {
constexpr size_t FRAME_LEN=88;
constexpr unsigned SAMPLE_HZ=192000, BAUD=9600;
inline uint16_t be16(const uint8_t *p){return (uint16_t(p[0])<<8)|p[1];}
inline int16_t signed16(const uint8_t *p){return int16_t(be16(p));}
inline uint16_t crc16(const uint8_t *p,size_t n){
    uint16_t c=0xffff;
    while(n--){c^=uint16_t(*p++)<<8;for(int b=0;b<8;b++)c=c&0x8000?(c<<1)^0x1021:c<<1;}
    return c^0xffff;
}
inline bool valid(const uint8_t *p){
    return p[0]==0x26 && p[1]==0x54 && p[2]==0x01 &&
        crc16(p+1,85)==be16(p+86);
}
inline float flow(float q,unsigned protocol){return q/(protocol>=5?3.2767f:6.5534f);}
inline float head(float h,unsigned protocol){return h/(protocol>=5?1638.35f:3276.7f);}
struct Reading {
    int16_t q=0,h=0;
    uint8_t id[3]={},mode=0,temp_raw=0;
    uint16_t address=0, eeprom_address=0;
    uint8_t eeprom_data[4]={};
    uint8_t block[16]={};
};
inline bool eeprom_address_valid(uint16_t a){return a<=508 && a%4==0;}
inline Reading parse(const uint8_t*p){
    Reading r;
    memcpy(r.id,p+22,3);r.mode=p[25];r.q=signed16(p+30);r.h=signed16(p+32);
    r.temp_raw=p[45];r.address=be16(p+62);memcpy(r.block,p+64,16);
    r.eeprom_address=be16(p+80);memcpy(r.eeprom_data,p+82,4);return r;
}
// 9600 8N1, sampling at 20x baud rate. Each byte resynchronizes to its start edge.
struct Uart {
    uint8_t frame[FRAME_LEN]={},byte=0,len=0;
    uint32_t last_byte=0;
    int16_t phase=-1;
    bool last=true;
    unsigned framing=0;
    void reset(){phase=-1;len=0;last=true;last_byte=0;}
    template<class Callback> void input(bool bit,uint32_t tick,Callback cb){
        if(len && uint32_t(tick-last_byte)>600)len=0;
        if(phase<0){
            if(last&&!bit){phase=0;byte=0;}
        }else{
            ++phase;
            if(phase==10 && bit){phase=-1;len=0;}
            else if(phase>=30 && phase<=170 && (phase-10)%20==0){
                byte|=uint8_t(bit)<<((phase-30)/20);
            }else if(phase==190){
                phase=-1;
                if(!bit){if(len>=3)++framing;len=0;}
                else{
                    last_byte=tick;
                    if(len==0){if(byte==0x26)frame[len++]=byte;}
                    else if(len==1&&byte!=0x54){len=0;if(byte==0x26)frame[len++]=byte;}
                    else if(len==2&&byte!=0x01){len=0;if(byte==0x26)frame[len++]=byte;}
                    else{
                        frame[len++]=byte;
                        if(len==FRAME_LEN){cb(frame,valid(frame));len=0;}
                    }
                }
            }
        }
        last=bit;
    }
};
// 11 samples = 57.3 us, notching the ~17.9 kHz interference found in the capture.
// Dynamic amplitude tracking and both polarities. Manual threshold can be
// selected in ADC counts for difficult or AC-shifted signals.
struct Receiver {
    static constexpr int N=11;
    int history[N]={},sum=0,idx=0;
    int32_t lo=0,hi=0; // Q8 ADC counts
    bool init=false;
    uint32_t tick=0,last_valid=0,last_error=0,err_tick=0;
    bool had_valid=false, pending_error=false;
    Uart uart[2];
    uint16_t filtered=0,min_adc=4095,max_adc=0,span=0;
    void reset(){*this=Receiver();}
    template<class Callback> void input(uint16_t adc,int manual,Callback cb){
        ++tick;
        if(adc<min_adc)min_adc=adc;
        if(adc>max_adc)max_adc=adc;
        if(!init){for(auto &a:history)a=adc;sum=adc*N;lo=hi=int32_t(adc)<<8;init=true;}
        sum+=adc-history[idx];history[idx]=adc;if(++idx==N)idx=0;
        // retain fraction to resolve small signals
        int32_t v=(sum<<8)/N;filtered=v>>8;
        if(v<lo)lo=v;else lo+=(v-lo+1023)/1024;
        if(v>hi)hi=v;else hi-=(hi-v+1023)/1024;
        span=(hi-lo)>>8;
        int32_t th=manual>=0?manual*256:(hi+lo)/2;
        if(pending_error && uint32_t(tick-err_tick)>400){
            pending_error=false;last_error=tick;cb(nullptr,false);
        }
        if(manual<0 && span<3){uart[0].reset();uart[1].reset();return;}
        bool high=v>th;
        for(int p=0;p<2;++p)uart[p].input(high^(p==1),tick,[&](const uint8_t*f,bool ok){
            if(ok){
                pending_error=false;
                if(!had_valid || uint32_t(tick-last_valid)>400){
                    last_valid=tick;had_valid=true;cb(f,true);
                }
            }else if(!had_valid||uint32_t(tick-last_valid)>400){
                if(!pending_error){pending_error=true;err_tick=tick;}
            }
        });
    }
};
// Advertisement bytes per AlphaDecoder F2 description. The manufacturer bytes
// and short name are compatibility fields, not OpenAlphaReader's identity.
inline size_t advertisement(uint8_t*out,bool active,uint8_t seq,unsigned version,
                             const Reading&r,uint16_t addr,const uint8_t data[4]){
    const uint8_t prefix[]={6,8,'M','I','4','0','1',22,0xff,0x14,0xf2,0x11,1,0,3};
    memcpy(out,prefix,sizeof(prefix));
    out[10]=active?0xf2:0xf0;out[12]=uint8_t(version);out[13]=seq;
    memcpy(out+15,r.id,3);out[18]=uint16_t(r.q)>>8;out[19]=r.q;
    out[20]=uint16_t(r.h)>>8;out[21]=r.h;out[22]=r.mode;out[23]=r.temp_raw;
    out[24]=addr>>8;out[25]=addr;memcpy(out+26,data,4);
    if(!active)memset(out+15,0,15);
    return 30;
}
}
