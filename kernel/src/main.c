#include "uart.h"
#include "shell.h"
#include "mailbox.h"
#include "dtb.h"
#include "exception.h"
#include "timer.h"
#include "allocate.h"
#include "thread.h"
#include "library.h"
#include "process.h"
#include "allocate.h"
#include "mmu.h"
#include "vfs.h"


extern void* dtb_addr;

extern unsigned long _get_el();

// asm volatile("brk #0xF000");

int main(){
    asm volatile("mov x2, 0x200000");
    asm volatile("msr ttbr0_el1, x2");

    uart_init();
    uart_send_str("[Info] Enter kernel main \n");


    fdt_traverse(initramfs_callback);
    
    startup_alloc();

    four_level_translation();
    
    
    init_vfs();

    unsigned long el;
    el = _get_el();
    // asm volatile("mrs %0, CurrentEL" : "=r"(el));
    // el = (el >> 2) & 0x3;
    uart_send_str("[Info] Current EL mode : ");
    uart_send_uint((unsigned int)el); uart_send_str("\n");
    
 
    // ========== test ==========
    // enable_uart_interrupt();
    // disable_TX_interrupt();
    // enable_RX_interrupt();
    // enable_interrupt();
    // ========== test ==========


    enable_timer_interrupt(); 
    timer_IRQ_routing_set(); 
    
    thread_init();
    
    // create_userprog("/initramfs/vfs1.img");
    create_vfs_userprog("/initramfs/vfs1.img");
    enable_user_timer();

    // unsigned long freq;
    // asm volatile("mrs %0, cntfrq_el0" : "=r" (freq));
    // unsigned long expire_time = (freq >> 5);
    
    add_timer((timer_callback)schedule, nullptr, MS(SCHE_CYCLE));
    // add_timer_ms((timer_callback)schedule, nullptr,  DEFAULT_TIMEOUT);
    // add_timer_sec((timer_callback)schedule, nullptr,  3);

    enable_interrupt();
    idle();

    uart_send_str("\n[Info] Jump to Shell...\n");
    shell();
    
    while(1) {
        asm volatile("nop"); // 模擬 user program
    }
    return 0;
}



