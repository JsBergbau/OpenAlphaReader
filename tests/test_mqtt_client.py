#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Exercise the actual MQTT client with a simulated TCP socket and clock."""
import os, subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'OpenAlphaReader/net_mqtt.h').read_text()
body=src[src.index('class Mqtt {'):]
shim=r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>
uint32_t t=0;
uint32_t millis(){return t;}
std::deque<uint8_t> in;
std::vector<uint8_t> out;
struct WiFiClient{
 bool connection=false;
 void setTimeout(unsigned){}
 bool connect(const char*,uint16_t){connection=true;return true;}
 void stop(){connection=false;in.clear();}
 bool connected(){return connection;}
 int available(){return in.size();}
 int read(){int r=in.front();in.pop_front();return r;}
 size_t write(const uint8_t*data,size_t n){out.insert(out.end(),data,data+n);return n;}
};
'''
main=r'''
int main(){
 Mqtt m;
 m.connect("broker",1883,"reader","","");
 assert(out.size()>12&&out[0]==0x10&&out[10]==0&&out[11]==120);
 in={0x20,0x02,0,0};m.loop();assert(m.online);out.clear();
 t=59999;m.loop();assert(out.empty());
 t=60000;m.loop();assert(out==std::vector<uint8_t>({0xc0,0x00}));
 in={0xd0,0x00};m.loop();out.clear();
 t=80000;assert(m.publish("data","{}",0));out.clear();
 t=139999;m.loop();assert(out.empty());
 t=140000;m.loop();assert(out==std::vector<uint8_t>({0xc0,0x00}));
 t=150001;m.loop();assert(!m.online);
 // Run normal 20-second publication intervals: no separate keepalive ping.
 t=160000;out.clear();m.connect("broker",1883,"reader","","");
 in={0x20,0x02,0,0};m.loop();
 for(int i=0;i<12;++i){
   t+=20000;out.clear();m.loop();assert(out.empty());
   assert(m.publish("data","{}",0));
 }
 puts("PASS: actual MQTT CONNECT keepalive 120 s, PINGREQ after 60 s idle, PINGRESP, timeout, regular measurement traffic");
}
'''
b=root/'tests/.build';b.mkdir(exist_ok=True)
cpp=b/'mqtt_client_generated.cpp';cpp.write_text(shim+body+main)
binary=b/'mqtt_client_generated'
subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-Wall','-Wextra',str(cpp),'-o',str(binary)],check=True)
subprocess.run([str(binary)],check=True)
