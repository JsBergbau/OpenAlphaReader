// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <Arduino.h>
#include <WiFi.h>

// Minimal MQTT 3.1.1 client. Exactly one QoS1 PUBLISH can be in flight.
// No retained data, no subscriptions, clean session, reconnect at-least-once.
class Mqtt {
    static constexpr uint16_t KEEPALIVE_S=120;
    static constexpr uint32_t PING_IDLE_MS=60000;
    WiFiClient socket;
    uint8_t rx[32];
    // Core 0 only, synchronous writes; avoid 1.8 KiB automatic stack frame.
    uint8_t tx[1800];
    unsigned used=0, expected=0, rem=0, mult=1, header=0;
    uint8_t type=0;
    uint16_t next_id=1,pending=0;
    uint32_t last_io=0,sent_at=0;
    bool awaiting=false, ping=false, ack=false;
    static void field(uint8_t*&p,const char*s){size_t n=strlen(s);*p++=n>>8;*p++=n;memcpy(p,s,n);p+=n;}
    bool send(uint8_t type,const uint8_t*data,size_t n){
        uint8_t h[5];int k=0;h[k++]=type;size_t left=n;
        do{uint8_t b=left%128;left/=128;h[k++]=b|(left?128:0);}while(left);
        if(socket.write(h,k)!=size_t(k)||(n&&socket.write(data,n)!=n)){stop();return false;}
        last_io=millis();return true;
    }
    void packet(){
        switch(type){
        case 0x20: if(expected==2 && rx[1]==0){awaiting=false;online=true;}else stop();break;
        case 0x40: if(expected==2 && pending==((uint16_t(rx[0])<<8)|rx[1])){pending=0;ack=true;}break;
        case 0xd0: ping=false;break;
        default: break;
        }
    }
public:
    bool online=false;
    void stop(){
        socket.stop();online=false;awaiting=false;pending=0;ack=false;ping=false;
        header=used=expected=rem=0;mult=1;
    }
    bool ready()const{return online&&!pending;}
    bool take_ack(){bool a=ack;ack=false;return a;}
    void connect(const char*host,uint16_t port,const char*client,const char*user,const char*pass){
        stop();socket.setTimeout(1500);
        if(!socket.connect(host,port))return;
        uint8_t *data=tx,*p=data;
        field(p,"MQTT");*p++=4;*p++=2|(*user?0x80:0)|(*user&&*pass?0x40:0);*p++=KEEPALIVE_S>>8;*p++=KEEPALIVE_S&255;
        field(p,client);if(*user){field(p,user);if(*pass)field(p,pass);}
        awaiting=true;sent_at=millis();
        send(0x10,data,p-data);
    }
    bool publish(const char*topic,const char*json,unsigned qos){
        if(!ready())return false;
        uint8_t *data=tx,*p=data;size_t n=strlen(json);
        if(strlen(topic)+n+4>sizeof(tx))return false;
        field(p,topic);
        if(qos){pending=next_id++;if(!next_id)next_id=1;*p++=pending>>8;*p++=pending;sent_at=millis();}
        memcpy(p,json,n);p+=n;return send(qos?0x32:0x30,data,p-data);
    }
    void loop(){
        if(!socket.connected()){if(online||awaiting)stop();return;}
        for(int budget=0;budget<256&&socket.available();++budget){
            int c=socket.read();if(c<0)break;last_io=millis();
            if(header==0){type=c;header=1;rem=0;mult=1;used=0;}
            else if(header==1){
                rem+=(c&127)*mult;if(mult>128*128*128||rem>sizeof(rx)){stop();return;}
                if(c&128)mult*=128;else{expected=rem;header=2;if(!expected){packet();header=0;}}
            }else{
                rx[used++]=c;if(used==expected){packet();header=0;used=0;}
            }
        }
        uint32_t now=millis();
        if((awaiting||pending||ping)&&uint32_t(now-sent_at)>10000){stop();return;}
        if(online&&!pending&&!ping&&uint32_t(now-last_io)>=PING_IDLE_MS){ping=true;sent_at=now;send(0xc0,nullptr,0);}
    }
};
