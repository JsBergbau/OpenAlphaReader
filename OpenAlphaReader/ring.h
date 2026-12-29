// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
namespace oar {
template<class T> class Ring {
    T* records=nullptr;
    size_t capacity_=0,start=0,size_=0;
    bool owns=false;
public:
    uint64_t lost=0;
    Ring()=default;
    Ring(const Ring&)=delete;Ring&operator=(const Ring&)=delete;
    ~Ring(){if(owns)free(records);}
    bool allocate(size_t n){
        if(records)return false;
        records=(T*)calloc(n,sizeof(T));if(!records)return false;capacity_=n;owns=true;return true;
    }
    // Attach fixed SRAM storage; its previous contents are inaccessible
    // until a validated checkpoint explicitly restores the indices.
    bool attach(T* storage,size_t n){
        if(records||!storage||!n)return false;
        records=storage;capacity_=n;return true;
    }
    size_t start_index()const{return start;}
    bool restore(size_t first,size_t count,uint64_t lost_count){
        if(!capacity_||first>=capacity_||count>capacity_)return false;
        start=first;size_=count;lost=lost_count;return true;
    }
    size_t capacity()const{return capacity_;}
    size_t size()const{return size_;}
    T& at(size_t n){return records[(start+n)%capacity_];}
    const T& at(size_t n)const{return records[(start+n)%capacity_];}
    void push(const T&x){
        if(!capacity_){if(!x.sent)++lost;return;}
        if(size_==capacity_){if(!at(0).sent)++lost;start=(start+1)%capacity_;--size_;}
        at(size_++)=x;
    }
    // A group (one or two sensor rows) is always inserted/evicted together.
    // Generic push() remains for standalone use/tests.
    void push_group(const T* items,size_t n){
        if(!n)return;
        if(n>capacity_){for(size_t i=0;i<n;++i)if(!items[i].sent)++lost;return;}
        while(size_+n>capacity_){
            const auto group=at(0).seq;
            do{if(!at(0).sent)++lost;start=(start+1)%capacity_;--size_;}
            while(size_&&at(0).seq==group);
        }
        for(size_t i=0;i<n;++i)at(size_++)=items[i];
    }
    T* find(uint64_t seq,unsigned pump){
        for(size_t i=0;i<size_;++i)if(at(i).seq==seq&&at(i).pump==pump)return &at(i);
        return nullptr;
    }
    void mark_attempted(uint64_t seq){
        for(size_t i=0;i<size_;++i)if(at(i).seq==seq)at(i).attempted=true;
    }
    size_t pending_groups()const{
        size_t n=0;uint64_t prev=0;bool seen=false;
        for(size_t i=0;i<size_;++i)if(!at(i).sent&&(!seen||at(i).seq!=prev)){++n;prev=at(i).seq;seen=true;}
        return n;
    }
    T* first_pending(){for(size_t i=0;i<size_;i++)if(!at(i).sent)return &at(i);return nullptr;}
    bool mark(uint64_t seq){bool found=false;for(size_t i=0;i<size_;i++)if(at(i).seq==seq){at(i).sent=true;found=true;}return found;}
    size_t pending()const{size_t n=0;for(size_t i=0;i<size_;i++)if(!at(i).sent)++n;return n;}
};
}
