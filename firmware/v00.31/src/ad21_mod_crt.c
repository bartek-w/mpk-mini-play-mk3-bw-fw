#include "ad21_fw.h"

extern uint32_t __mod_bss_start;
extern uint32_t __mod_bss_end;

void mod_crt_init(void) {
    uint32_t *p = &__mod_bss_start;
    while (p < &__mod_bss_end) {
        *p++ = 0u;
    }
}
