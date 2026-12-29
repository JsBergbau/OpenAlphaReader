// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <Arduino.h>
inline uint8_t mock_flash[4*1024*1024];
inline bool mock_corrupt_write=false;
inline unsigned mock_writes=0;
inline void flash_range_erase(uint32_t off,size_t count){
    assert(mock_lock&&mock_idle&&mock_irq);assert(off+count<=sizeof(mock_flash));
    memset(mock_flash+off,0xff,count);
}
inline void flash_range_program(uint32_t off,const uint8_t*data,size_t count){
    assert(mock_lock&&mock_idle&&mock_irq);assert(off+count<=sizeof(mock_flash));
    for(size_t n=0;n<count;n++)mock_flash[off+n]&=data[n];
    if(mock_corrupt_write)mock_flash[off]^=1;
    ++mock_writes;
}
