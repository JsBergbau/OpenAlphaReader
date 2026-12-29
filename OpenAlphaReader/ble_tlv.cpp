// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
// The SDK calls these flash APIs before Arduino setup(). Redirect the calls
// at link time to BTstack's official empty TLV implementation.
// A/B safety: never initialize or write a flash bank inside an executable.
#include <btstack_tlv_flash_bank.h>
#include <btstack_tlv_none.h>
#include <pico/btstack_flash_bank.h>
extern "C" const hal_flash_bank_t *__wrap_pico_flash_bank_instance(void){
    // Only the SDK's setup_tlv calls this, and passes its result to the
    // wrapped initialization below. No flash bank is necessary.
    return nullptr;
}
extern "C" const btstack_tlv_t *__wrap_btstack_tlv_flash_bank_init_instance(
        btstack_tlv_flash_bank_t*,const hal_flash_bank_t*,void*){
    return btstack_tlv_none_init_instance();
}
