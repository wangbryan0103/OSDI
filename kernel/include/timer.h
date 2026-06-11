#ifndef TIMER_H
#define TIMER_H
#include "mmu.h"


// 0	nCNTPSIRQ	IRQ	Secure Physical Timer            → IRQ 開關
// 1	nCNTPNSIRQ	IRQ	Non-secure Physical Timer（常用的）→ IRQ 開關
// 2	nCNTHPIRQ	IRQ	Hypervisor Timer                 → IRQ 開關
// 3	nCNTVIRQ	IRQ	Virtual Timer                    → IRQ 開關
// 4	nCNTPSFIQ	FIQ	Secure Physical Timer            → FIQ 開關，會 override bit 0
// 5	nCNTPNSFIQ	FIQ	Non-secure Physical Timer        → FIQ 開關，會 override bit 1
// 6	nCNTHPFIQ	FIQ	Hypervisor Timer                 → FIQ 開關，會 override bit 2
// 7	nCNTVFIQ	FIQ	Virtual Timer                    → FIQ 開關，會 override bit 3
#define CORE0_TIMER_IRQ_CTRL (unsigned long) p2v(0x40000040) // p.13



typedef void (*timer_callback)(void *arg);

typedef struct timer {
    struct timer* prev;  
    struct timer* next;  
    timer_callback callback; 
    void* arg;
    unsigned long expired_tick; // 絕對 

    unsigned long register_time;
    unsigned long duration;
} timerNode;

extern timerNode* timerHeadNode;  

void timer_IRQ_routing_set();
void enable_timer_interrupt();
void disable_timer_interrupt();

void setTimeout(char *message, unsigned long seconds);
void add_timer_sec(timer_callback callback, void *message, unsigned long seconds);
void add_timer_tick(timer_callback callback, void *message, unsigned long tick);
void add_timer_ms(timer_callback callback, void *message, unsigned long ms);
void enable_user_timer();



void timer_handler();


#define read_sysreg(r) ({        \
    unsigned long __val;         \
    asm volatile("mrs %0, " #r   \
                 : "=r"(__val)); \
    __val;                       \
})

#define write_sysreg(r, __val) ({                \
    asm volatile("msr " #r ", %0" ::"r"(__val)); \
})



unsigned long get_current_msec();

#define S(n) (n * 1000LL)
#define MS(n) (n * 1LL)


#define DEFAULT_TIMEOUT 30LL
#define SCHE_CYCLE 30LL

void print_timer_list();
void add_timer(timer_callback(cb), void* arg, unsigned long duration);
// void time_iqr_trigger(unsigned int second);
// void core_timer_enable();
#endif

