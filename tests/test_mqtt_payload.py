#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Exercise actual serializer from main.cpp on the host, using a tiny String adapter."""
import json, os, pathlib, subprocess
root=pathlib.Path(__file__).resolve().parents[1]
src=(root/'OpenAlphaReader/main.cpp').read_text()
serializer=src[src.index('static String quote('):src.index('static Record sample(')]
serializer+=src[src.index('static void append_live_pumps('):src.index('static void pumps_json(')]
shim=r'''
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include "measurement.h"
#include "protocol.h"
struct String {
 std::string x;
 String()=default;
 String(const char*s):x(s){}
 template<class T,typename std::enable_if<std::is_integral<T>::value,int>::type=0> String(T n):x(std::to_string(n)) {}
 String(float n,int d){char b[100];snprintf(b,sizeof(b),"%.*f",d,n);x=b;}
 void reserve(size_t n){x.reserve(n);}
 const char*c_str()const{return x.c_str();}
 String&operator+=(const String&s){x+=s.x;return *this;}
 String&operator+=(char c){x+=c;return *this;}
 friend String operator+(String a,const String&b){a+=b;return a;}
};
using oar::Record;
struct Config{bool diag=false,counters=false,ee_mqtt=false,second=false;}cfg;
bool mqtt_diagnostics(const Config&c){return c.diag;}
bool mqtt_counters(const Config&c){return c.counters;}
const char* device="OpenAlphaReader-TEST";
uint64_t boot_id=99;
struct Snapshot{
 unsigned overruns=2,valid=1,last_ms=5,adc_min=4,adc_max=62,adc_span=30,eeprom_words=8;
} core0_snapshot;
Record snapshots[2];
Record sample(unsigned n,bool advance){if(advance)std::abort();return snapshots[n];}
unsigned millis(){return 20;}

'''
main=r'''
int main(){
 Record r{},p2{};r.seq=p2.seq=19;r.profile=p2.profile=1;r.source_boot=p2.source_boot=99;r.timestamp=p2.timestamp=1700000000;
 r.q=655.34;r.h=3276.7;r.mode=4;r.id[0]=0;r.id[1]=0x12;r.id[2]=0x34;r.active=true;r.valid=100;r.crc=3;
 p2.pump=1;p2.valid=5;p2.crc=2;
 puts(mqtt_json(r,nullptr).c_str());
 puts(mqtt_json(r,&p2).c_str());
 r.active=false;r.timestamp=0;puts(mqtt_json(r,nullptr).c_str());
 cfg.counters=true;puts(mqtt_json(r,&p2).c_str());
 cfg.diag=true;cfg.counters=false;puts(mqtt_json(r,nullptr).c_str());
 r.active=true;r.ee_known=true;r.eeprom_addr=20;r.eeprom_data[0]=0xc0;r.eeprom_data[1]=0x5e;r.eeprom_data[2]=0xf3;r.eeprom_data[3]=0x2a;cfg.ee_mqtt=true;
 puts(mqtt_json(r,&p2).c_str());
 snapshots[0]=r;snapshots[1]=p2;
 String live="{\"timestamp\":1700000000";append_live_pumps(live,false);live+="}";puts(live.c_str());
 cfg.second=true;live="{\"timestamp\":null";append_live_pumps(live,false);live+="}";puts(live.c_str());
 String state="{";state+="\"other\":true";append_live_pumps(state,true);state+="}";puts(state.c_str());
}
'''
b=root/'tests/.build';b.mkdir(exist_ok=True)
cpp=b/'test_mqtt_generated.cpp';cpp.write_text(shim+serializer+main)
binary=b/'test_mqtt_generated'
subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-I',str(root/'OpenAlphaReader'),str(cpp),'-o',str(binary)],check=True)
a,dual,off,counters,diag,ee,live,live2,state=map(json.loads,subprocess.check_output([str(binary)],text=True).splitlines())
assert a=={'timestamp':1700000000,'flow_l_h':100.0,'head_m':1.0,'mode':4,'pump_id':'001234'},a
assert dual==dict(a,p2_flow_l_h=None,p2_head_m=None,p2_mode=None,p2_pump_id=None)
assert off==dict.fromkeys(a,None)
assert counters==dict(off,crc_errors=3,valid_frames=100,p2_flow_l_h=None,p2_head_m=None,p2_mode=None,p2_pump_id=None,p2_crc_errors=2,p2_valid_frames=5)
assert diag==dict(off,device='OpenAlphaReader-TEST',boot_id=99,seq=19)
assert ee['eeprom']=={'address':20,'data':'c05ef32a'} and ee['p2_eeprom'] is None
p1={k:v for k,v in a.items() if k!='timestamp'}
p1.update(pump=1,receiving=True)
p2=dict.fromkeys(('flow_l_h','head_m','mode','pump_id'),None);p2.update(pump=2,receiving=False)
assert live=={'timestamp':1700000000,'pumps':[p1]},live
assert live2=={'timestamp':None,'pumps':[p1,p2]},live2
assert state['pumps'][0]==dict(p1,crc_errors=3,valid_frames=100,adc_overruns=2,age_ms=15,adc_min=4,adc_max=62,adc_span=30,adc_raw_span=58,eeprom_words=8)
assert state['pumps'][1]['crc_errors']==2 and state['pumps'][1]['receiving'] is False
assert 'web.on("/api/pumps",HTTP_GET,pumps_json);' in src
route=src[src.index('static void pumps_json('):src.index('static void state_json(')]
assert 'if(!auth())return;' in route and 'no-store' in route
print('PASS: live API: compact one- and two-pump payload, null values, non-consuming snapshot, state diagnostics preserved')
print('PASS: actual MQTT serializer: compact one- and two-pump payloads, null heartbeat, independent counters and diagnostics, EEPROM')
