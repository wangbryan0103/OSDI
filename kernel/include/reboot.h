#ifndef REBOOT_H
#define REBOOT_H

#include "mmu.h"
#define PM_RSTC               0x3F10001C    // Power Management Reset Controller ( 24:31 -> PM_PASSWORD )


#define PM_RSTC_RESET_HARD    0x00000020    // 硬體 reset
#define PM_RSTC_RESET_SOFT    0x00000010    // 軟體 reset
#define PM_WDOG               (unsigned long)p2v(0x3F100024)    // Power Management Watchdog Timer

#define PM_PASSWORD           0x5A000000    // 放在 Reset Contorller 的最高 8 bits (避免不小心重啟)



void set(long addr, unsigned int value);
void reset(int tick);
void reboot();
#endif