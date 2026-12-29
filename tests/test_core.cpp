// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/protocol.h"
#include "../OpenAlphaReader/ring.h"
#include <cassert>
#include <cstdio>
#include <cmath>

using namespace oar;
void make_frame(uint8_t*p){
    memset(p,0,FRAME_LEN);p[0]=0x26;p[1]=0x54;p[2]=1;p[3]=0xe7;
    p[22]=0x00;p[23]=0x12;p[24]=0x34;p[25]=4;
    p[30]=0xff;p[31]=0x9c;p[32]=0x0d;p[33]=0xef;p[45]=26;p[62]=0xe4;p[63]=0xd0;
    for(int i=64;i<80;i++)p[i]=i;
    p[80]=0;p[81]=0x14;p[82]=0xc0;p[83]=0x5e;p[84]=0xf3;p[85]=0x2a;
    auto c=crc16(p+1,85);p[86]=c>>8;p[87]=c;
}
void uart_test(bool inverted,bool corrupt){
    Receiver r;uint8_t p[FRAME_LEN];make_frame(p);
    if(corrupt)p[50]^=1;
    unsigned good=0,bad=0;
    auto callback=[&](const uint8_t*f,bool ok){if(ok){++good;assert(!memcmp(f,p,FRAME_LEN));}else ++bad;};
    int k=0;
    auto bit=[&](bool v,int n=20){
        for(int i=0;i<n;i++,k++){
            int interference=int(10*std::sin(k*2*3.14159265358979*17878/192000.0));
            r.input(1200+((v^inverted)?35:0)+interference,-1,callback);
        }
    };
    bit(true,1000);
    for(auto byte:p){bit(false);for(int i=0;i<8;i++)bit((byte>>i)&1);bit(true);}
    bit(true,1000);
    if(corrupt){assert(good==0&&bad==1);}else{assert(good==1&&bad==0);}
}
int main(){
    uint8_t f[FRAME_LEN];make_frame(f);assert(valid(f));
    auto p=parse(f);assert(p.q==-100&&p.h==3567&&p.mode==4&&p.address==0xe4d0);
    assert(p.eeprom_address==0x14&&p.eeprom_data[0]==0xc0&&p.eeprom_data[3]==0x2a);
    assert(eeprom_address_valid(0)&&eeprom_address_valid(508)&&!eeprom_address_valid(510)&&!eeprom_address_valid(0xf850));
    assert(std::fabs(flow(p.q,1)+15.259f)<0.01);
    assert(std::fabs(flow(p.q,5)-2*flow(p.q,1))<0.001);
    assert(std::fabs(head(p.h,1)-1.0886f)<0.001);
    uart_test(false,false);uart_test(true,false);uart_test(false,true);
    uint8_t ad[31],data[4]={1,2,3,4};assert(advertisement(ad,true,42,1,p,0x01fc,data)==30);
    assert(ad[10]==0xf2&&ad[11]==0x11&&ad[13]==42&&ad[18]==0xff&&ad[19]==0x9c&&ad[24]==1&&ad[25]==0xfc&&ad[29]==4);
    advertisement(ad,false,43,1,p,0,data);assert(ad[10]==0xf0&&ad[18]==0&&ad[29]==0);
    struct R{uint64_t seq;bool sent;};
    Ring<R> r;assert(r.allocate(3));r.push({1,false});r.push({2,false});r.push({3,false});assert(r.pending()==3);
    assert(r.mark(1));assert(r.pending()==2);r.push({4,false});assert(r.lost==0&&r.first_pending()->seq==2);
    r.push({5,false});assert(r.lost==1&&r.first_pending()->seq==3);assert(!r.mark(1));assert(r.mark(3));assert(r.pending()==2);
    puts("PASS: CRC, EEPROM offset and bounds, signed scaling, 9600 8N1 both polarities, CRC rejection, BLE fields, ring overwrite and ACK");
}
