#include "uart.h"
#include "exception.h"
#include "shell.h"
#include "timer.h"
#include "library.h"
#include "task_queue.h"
#include "system_call.h"
#include "thread.h"
#include "allocate.h"
#include "timer.h"



void enable_interrupt() { asm volatile("msr DAIFClr, 0xf"); }
void disable_interrupt() { asm volatile("msr DAIFSet, 0xf"); }


unsigned long disable_IRQ() {
    unsigned long tmp = read_sysreg(DAIF);
    disable_interrupt();
    return tmp;
}
void restore_IRQ(unsigned long flag) { write_sysreg(DAIF, flag); }



char read_buffer[BUFFER_MAX_SIZE];
char write_buffer[BUFFER_MAX_SIZE];
int read_begin  = 0;
int read_end    = 0;
int write_begin = 0;
int write_end   = 0;

void enable_TX_interrupt()  { *AUX_MU_IER_REG |=   0b10;  }
void disable_TX_interrupt() { *AUX_MU_IER_REG &= ~(0b10); }

void enable_RX_interrupt()  { *AUX_MU_IER_REG |=   0b01;  }
void disable_RX_interrupt() { *AUX_MU_IER_REG &= ~(0b01); }

int RX_FIFO_not_empty()     { return (*AUX_MU_LSR_REG & 0x01); }
int TX_FIFO_empty()         { return (*AUX_MU_LSR_REG & 0x20); }

void enable_uart_interrupt() {
    *(volatile unsigned int*) AUX_MU_IER_REG |= 0b11;
    *ENABLE_IRQS1 |= (1<<29);
}
void disable_uart_interrupt() { 
    *(volatile unsigned int*) AUX_MU_IER_REG &= ~(0b11);
    *DISABLE_IRQS1 |= (1<<29);
}

void uart_RX_handler(){
    // uart_send_str("[Info] Entry uart RX handler\n");
    // disable_RX_interrupt();
    disable_interrupt();
    if(RX_FIFO_not_empty() != 1) return;
    char c = *(volatile unsigned int*) AUX_MU_IO_REG;

    int next = (read_end + 1) % BUFFER_MAX_SIZE;
    if (next == read_begin) return; 

    if (c != '\r' && c != '\n') {
        read_buffer[read_end] = c;
        read_end = next;
        if(c >= 32 && c <= 126){
            write_buffer[write_end] = c;
            write_end = (write_end + 1) % BUFFER_MAX_SIZE;
            enable_TX_interrupt();
            enable_RX_interrupt();
            enable_interrupt();
        }
    } else {
        read_buffer[read_end] = '\0';
        read_end = (read_end + 1) % BUFFER_MAX_SIZE;

        write_buffer[write_end] = '\r';
        write_end = (write_end + 1) % BUFFER_MAX_SIZE;

        write_buffer[write_end] = '\n';
        write_end = (write_end + 1) % BUFFER_MAX_SIZE;

        enable_TX_interrupt();
        enable_RX_interrupt(); 
        //disable_RX_interrupt();
        enable_interrupt();
        async_shell();
        // enable_RX_interrupt(); 
    }
}


void uart_TX_handler(){
    // uart_send_str("[Info] Entry uart TX handler\n");
    // disable_TX_interrupt();
    disable_interrupt();
    while (write_begin != write_end) {
        if (!TX_FIFO_empty()) break;  // FIFO 還沒空，先跳出
        *AUX_MU_IO_REG = write_buffer[write_begin];
        write_begin = (write_begin + 1) % BUFFER_MAX_SIZE;
    }

    if (write_begin == write_end) disable_TX_interrupt();  // buffer 空了才關閉中斷
    disable_TX_interrupt();
}


void uart_handler(){
    // uart_send_str("[Info] Entry uart handler\n");
    unsigned int iir = (*AUX_MU_IIR_REG >> 1) & 0b11;
    if (iir == 0b10) uart_RX_handler();      
    else if (iir == 0b01) uart_TX_handler();
}



void delay(unsigned long sec){
    unsigned long begin, end, curr, freq;
    asm volatile("mrs %0, cntfrq_el0" : "=r" (freq));
    asm volatile("mrs %0, cntpct_el0" : "=r" (begin));
    end = begin + sec * freq;
    asm volatile("mrs %0, cntpct_el0" : "=r" (curr));
    while(curr < end) asm volatile("mrs %0, cntpct_el0" : "=r" (curr));
}



// void timer_queue_handler(){
//     // uart_send_str("[Info] ===== timer_queue_handler() =====\n");
//     // disable_timer_interrupt(); // 進到interrupt 處理當前 timeout, 就可以先關閉 timer IRQ

//     unsigned long curr_time;
//     asm volatile("mrs %0, cntpct_el0" : "=r"(curr_time)); // 取得當前絕對時間 (tick)
//     timerNode* currNode = timerHeadNode;
//     if((timerHeadNode != nullptr) && (timerHeadNode->time <= curr_time)){ // 若 list 還有 node 且 Head 時間還比當前小 (能執行了)
//         // timerNode *curr = timerHeadNode;
//         if(timerHeadNode->callback == (timer_callback)&schedule) {
//             set_resched(curr_time);
//             unsigned int freq;
//             asm volatile("mrs %0, cntfrq_el0" : "=r" (freq));
//             unsigned int expire_time = (freq >> 5); 
//             add_timer_tick((timer_callback)schedule, 0, expire_time);
//             enable_interrupt();
//             schedule();
//             disable_interrupt();
//         }
//         else {
//             enable_interrupt();
//             timerHeadNode->callback(timerHeadNode->arg); // 執行callback function
//             disable_interrupt();
//         }

//         timerHeadNode = timerHeadNode->next; // 做完換下一個

//         if(timerHeadNode != nullptr){ // 若還有下一個 -> 做三件事
//             timerHeadNode->prev = nullptr;                                   // 1. 要刪掉反接
//             asm volatile("msr cntp_cval_el0, %0"::"r"(timerHeadNode->time)); // 2. 重新設定 cval
//             enable_timer_interrupt();                                        // 3. 啟動 timer interrupt
//         }
//     }
//     free(currNode);
// }




void el1_curr_sp1_IRQ_handler(){
    // uart_send_str("[Info] ========== el1_curr_sp1_IRQ_handler ==========\n");
    if (*IRQ_PENDING1 & (1 << 29)){
        unsigned int iir = (*AUX_MU_IIR_REG >> 1) & 0b11;
        if (iir == 0b10){
            disable_RX_interrupt();
            add_task(uart_RX_handler, nullptr, 1);
        } 
        else if (iir == 0b01){
            disable_TX_interrupt();
            add_task(uart_TX_handler, nullptr, 2);
        } 
    }
    else if(*(volatile unsigned int*)(CORE0_INTERRUPT_SOURCE) & 0b10){
        disable_timer_interrupt();
        // uart_send_str("[Info] ========== curr_IRQ_timer_handler ==========\n");
        timer_handler();
        return;
    }
    run_all_task();
}
// void el1_curr_sp1_IRQ_handler(){
//     disable_interrupt();
//     if (*IRQ_PENDING1 & (1 << 29)) uart_handler();
//     else if(*(volatile unsigned int*)(CORE0_INTERRUPT_SOURCE) & 0b10) timer_queue_handler();
//     enable_interrupt();
// }







void message_handler(){
    unsigned long spsr, elr, esr;
    asm volatile ("mrs %0, spsr_el1" : "=r"(spsr));
    asm volatile ("mrs %0, elr_el1"  : "=r"(elr));
    asm volatile ("mrs %0, esr_el1"   : "=r"(esr));
    
    uart_send_str("[Info] SPSR_EL1 = ");  uart_send_hex(spsr);
    uart_send_str("\n[Info] ELR_EL1 = "); uart_send_hex(elr);
    uart_send_str("\n[Info] SP_EL0 = ");  uart_send_hex(esr); uart_send_str("\n");
}


void timer_repeat_handler() {
    uart_send_str("[Info] ===== timer_repeat_handler() =====\n");
    unsigned long tick, freq;
    asm volatile ("mrs %0, cntpct_el0" : "=r" (tick));
    asm volatile ("mrs %0, cntfrq_el0" : "=r" (freq));
    unsigned long second = tick / freq;

    uart_send_str("[Info] time since booting : "); uart_send_int((unsigned int)second); uart_send_str(" sec\n");

    unsigned long tval = 2 * freq;
    asm volatile ("msr cntp_tval_el0, %0" :: "r" (tval));
    enable_timer_interrupt();
}



void el1_lower_64_sync_handler(TrapFrame_t* tf_reg){
    // unsigned long far, esr;
    // asm volatile("mrs %0, far_el1" : "=r"(far));
    // asm volatile("mrs %0, esr_el1" : "=r"(esr));
    // uart_send_str("[Abort] FAR="); uart_send_hex(far);
    // uart_send_str("  ESR="); uart_send_hex(esr); uart_send_str("\r\n");

    enable_interrupt();
    // enable_timer_interrupt();
    // enable_user_timer();
    
    // uart_send_str("[Info] ===== el1_lower_64_sync_handler() =====\n");
    unsigned long tmp =  disable_IRQ();
    unsigned long esr_el1_tmp; 
    asm volatile("mrs %0, esr_el1" : "=r"(esr_el1_tmp));
    restore_IRQ(tmp);
    // esr_el1
    //      [31:26] EC (Exception Class) 
    //                  0b010101 : Supervisor Call (SVC) from EL0
    //                  0b100100 : Data Abort (from lower EL)
    //                  0b100000 : Instruction Abort (from lower EL)

    //      [24:0] ISS (Instruction Specific Syndrome)
    //                  SVC 號碼（x8）會被存進 ISS
    //                  Data Abort 則會記錄 fault 訊息
    if (((esr_el1_tmp & 0xFC000000) >> 26) == 0b010101) {
        unsigned int sys_index = tf_reg->gregs[8];
        if (sys_index >= num_syscalls) {
            uart_send_str("[Error] Invalid system call\n");
            return;
        }   
        (syscall_table[sys_index])(tf_reg);
    }
    else if (((esr_el1_tmp & 0xFC000000) >> 26) == 0b100100){
        
        uart_send_str("[Error] Data Abort (from lower EL)\n");

        // unsigned long far, esr;
        // asm volatile("mrs %0, far_el1" : "=r"(far));
        // uart_send_str("[Error] unkown EC="); 
        // uart_send_uint((esr_el1_tmp>>26)&0x3F);
        // uart_send_str("  FAR="); uart_send_hex(far); uart_send_str("\n");
    }
    else if (((esr_el1_tmp & 0xFC000000) >> 26) == 0b100000){
        uart_send_str("[Error] Instruction Abort (from lower EL)\n");
    }
    else {
        uart_send_str("[Error] unkown error (from lower EL)\n");   
    }
    
}



void el1_lower_64_IRQ_handler(){
    // uart_send_str("[Info] ========== lower IRQ ==========\n");
    
    
    unsigned long tmp = disable_IRQ(); // disable_interrupt();
    
    unsigned int source = *(volatile unsigned int*)(CORE0_INTERRUPT_SOURCE);
    if (source & (1 << 1)) { // Core Timer IRQ
        // uart_send_str("[Info] ========== lower timer IRQ ==========\n");
        timer_handler();
    }
    restore_IRQ(tmp); // enable_interrupt();
}






