// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <cassert>
#include <cstdio>
struct MockSerial {template<class...T> void printf(const char*,T...){}};
inline MockSerial Serial;
inline bool mock_park_available=true;
inline bool mock_idle=false,mock_irq=false,mock_lock=false,mock_lock_available=true;
struct MockRP {
    void idleOtherCore(){assert(!mock_idle);mock_idle=true;}
    void resumeOtherCore(){assert(mock_idle);mock_idle=false;}
};
inline MockRP rp2040;
