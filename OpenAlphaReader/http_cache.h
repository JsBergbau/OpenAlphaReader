// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <stddef.h>
#include <string.h>
namespace oar {
inline bool ws(char c){return c==' '||c=='\t';}
inline char ascii_lower(char c){return c>='A'&&c<='Z'?char(c+('a'-'A')):c;}
inline bool token_eq(const char*start,const char*end,const char*word){
    while(start<end&&*word){if(ascii_lower(*start++)!=ascii_lower(*word++))return false;}
    return start==end&&!*word;
}
// HTTP qvalues as integers in [0,1000]. Invalid values are not accepted.
inline int quality(const char* p,const char* end){
    while(p<end&&ws(*p))++p;
    while(end>p&&ws(end[-1]))--end;
    if(p==end||(*p!='0'&&*p!='1'))return 0;
    int q=(*p++-'0')*1000;
    if(p==end)return q;
    if(*p++!='.')return 0;
    int step=100;
    while(p<end){if(!step||*p<'0'||*p>'9')return 0;q+=(*p++-'0')*step;step/=10;}
    return q<=1000?q:0;
}
enum class WebEncoding { Identity, Gzip, NotAcceptable };
inline WebEncoding web_encoding(const char* p){
    if(!p)return WebEncoding::Identity;
    int gzip=-1,identity=-1,wild=-1;
    while(*p){
        while(ws(*p)||*p==',')++p;
        const char* start=p;
        while(*p&&*p!=','&&*p!=';'&&!ws(*p))++p;
        const char* end=p;
        while(ws(*p))++p;
        int q=1000;
        while(*p&&*p!=','){
            if(*p==';'){
                ++p;while(ws(*p))++p;
                const char* name=p;while(*p&&*p!='='&&*p!=';'&&*p!=','&&!ws(*p))++p;
                const char* name_end=p;while(ws(*p))++p;
                if(*p=='='){
                    ++p;const char* val=p;while(*p&&*p!=','&&*p!=';')++p;
                    if(token_eq(name,name_end,"q"))q=quality(val,p);
                    continue;
                }
            }else ++p;
        }
        if(token_eq(start,end,"gzip"))gzip=q;
        else if(token_eq(start,end,"identity"))identity=q;
        else if(token_eq(start,end,"*"))wild=q;
    }
    const int g=gzip>=0?gzip:wild>=0?wild:0;
    const int i=identity>=0?identity:wild==0?0:1000;
    return g>0&&(g>=i||identity<0)?WebEncoding::Gzip:i>0?WebEncoding::Identity:g>0?WebEncoding::Gzip:WebEncoding::NotAcceptable;
}
// If-None-Match GET uses weak comparison. Tags for gzip and identity
// differ because their wire representations differ.
inline bool etag_matches(const char*p,const char*tag){
    if(!p||!tag)return false;
    while(*p){
        while(ws(*p)||*p==',')++p;
        if(*p=='*'){
            ++p;while(ws(*p))++p;
            if(!*p||*p==',')return true;
        }
        if(p[0]=='W'&&p[1]=='/')p+=2;
        const char*start=p;
        if(*p=='"'){++p;while(*p&&*p!='"')++p;if(*p=='"')++p;}
        else while(*p&&*p!=',')++p;
        const char*end=p;
        while(ws(*p))++p;
        if((!*p||*p==',')&&size_t(end-start)==strlen(tag)&&memcmp(start,tag,end-start)==0)return true;
        while(*p&&*p!=',')++p;
    }
    return false;
}
}
