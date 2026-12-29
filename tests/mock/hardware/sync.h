// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#pragma once
inline uint32_t save_and_disable_interrupts(){assert(mock_idle&&!mock_irq);mock_irq=true;return 0;}
inline void restore_interrupts(uint32_t){assert(mock_irq);mock_irq=false;}
