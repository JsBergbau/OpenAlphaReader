// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/protocol.h"
#include <cstdio>
#include <cstdlib>
int main(int argc,char**argv){
    oar::Receiver rx;uint16_t x;unsigned good=0,bad=0;
    int threshold=argc>1?atoi(argv[1]):-1;
    while(fread(&x,2,1,stdin)==1)rx.input(x,threshold,[&](const uint8_t*p,bool ok){
        if(ok){good++;auto r=oar::parse(p);printf("CRC OK %u q=%.2f h=%.4f\n",good,oar::flow(r.q,1),oar::head(r.h,1));}
        else bad++;
    });
    fprintf(stderr,"good=%u crc_error=%u\n",good,bad);return good?0:1;
}
