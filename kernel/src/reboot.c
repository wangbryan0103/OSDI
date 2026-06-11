#include "reboot.h"

void set(long addr, unsigned int value) {
    volatile unsigned int* point = (unsigned int*)addr;
    *point = value;
}

void reset(int watchdog) {                               // 等 wacthdog 之後做 reboot
    set(PM_RSTC, PM_PASSWORD | PM_RSTC_RESET_HARD);      // 設定硬體重啟
    set(PM_WDOG, PM_PASSWORD | watchdog);                // 1 tick = 1 us
}

void reboot() {
    reset(100);
    while (1);
}