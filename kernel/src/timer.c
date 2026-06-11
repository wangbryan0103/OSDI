#include "timer.h"
#include "exception.h"
#include "uart.h"
#include "allocate.h"
#include "library.h"
#include "thread.h"

timerNode *timerHeadNode = nullptr;

void print_timer_list() {
    uart_send_str("\n[Info] Timer List:\n");

    timerNode* curr = timerHeadNode;
    int count = 0;

    while (curr != nullptr) {
        uart_send_str("  [");
        uart_send_int(count);
        uart_send_str("] Node @ ");
        uart_send_hex((unsigned long)curr);
        uart_send_str("\n");

        uart_send_str("      callback : ");
        uart_send_hex((unsigned long)curr->callback);
        uart_send_str("\n");

        uart_send_str("      arg      : ");
        uart_send_hex((unsigned long)curr->arg);
        uart_send_str("\n");

        uart_send_str("      time     : ");
        uart_send_hex(curr->expired_tick);
        uart_send_str("\n");

        curr = curr->next;
        count++;
    }

    if (count == 0) {
        uart_send_str("  <empty>\n");
    } else {
        uart_send_str("[Info] Total Timer Nodes: ");
        uart_send_int(count);
        uart_send_str("\n");
    }
}



unsigned long get_current_msec() {
    unsigned long frq = read_sysreg(cntfrq_el0) / 1000;
    unsigned long current_count = read_sysreg(cntpct_el0);
    return (unsigned long)(current_count / frq);
}



void timer_IRQ_routing_set(){
    // 開啟 Core 0 的 Timer Interrupt ，讓 timer 可以產生中斷給CPU。
    unsigned int *addr = (unsigned int *)CORE0_TIMER_IRQ_CTRL;
    asm volatile(
        "mov w0, #2\n"
        "str w0, [%0]\n"
        :
        : "r"(addr)
        : "w0"
    );
}

void enable_user_timer() {
    // 打開讓user process可以用 mrs cntpct_el0 讀系統時間的權限
    unsigned long tmp;
    asm volatile("mrs %0, cntkctl_el1" : "=r"(tmp));
    tmp |= 1;
    asm volatile("msr cntkctl_el1, %0" : : "r"(tmp));
    // tmp = read_sysreg(CNTKCTL_EL1);
    // tmp |= 1;
    // write_sysreg(CNTKCTL_EL1, tmp);
}

// ========== el0 ,el1 公用 ==========
// [0]	ENABLE	設為 1 表示啟用 timer -> 目前用這個
// [1]	IMASK	設為 1 表示遮蔽中斷（Mask）
// [2]	ISTATUS	讀取用，表示目前是否觸發中斷
void enable_timer_interrupt(){
    asm volatile(
        "mov x0, #1\n"
        "msr cntp_ctl_el0, x0\n" 
    );
}

void disable_timer_interrupt(){
    asm volatile(
        "mov x0, #0\n"
        "msr cntp_ctl_el0, x0\n" 
    );
}


// ============================================================

timerNode *timeout_queue_head = 0, *timeout_queue_tail = 0;

void core_timer_enable() {
    write_sysreg(cntp_ctl_el0, 1); 
    unsigned long frq = read_sysreg(cntfrq_el0) / 1000;
    write_sysreg(cntp_tval_el0, frq * MS(SCHE_CYCLE));  // set expired time
    *(volatile unsigned int*)CORE0_TIMER_IRQ_CTRL = 2; // unmask timer interrupt
}

void core_timer_disable() {
    write_sysreg(cntp_ctl_el0, 0); // disable
    *(unsigned int*)CORE0_TIMER_IRQ_CTRL = 0;     // mask timer interrupt
}


void set_expired_time(unsigned long duration) {
    unsigned long frq = read_sysreg(cntfrq_el0) / 1000;
    write_sysreg(cntp_tval_el0, frq * MS(duration)); // ms
}






void add_timer(timer_callback(cb), void* arg, unsigned long duration) {
    // uart_send_str("[Info] ========== add_timer() ==========\n");
    timerNode *new_event = (timerNode *)alloc_byte(sizeof(timerNode));
    new_event->register_time = get_current_msec();
    new_event->duration = duration;
    new_event->callback = cb;
    new_event->arg = arg;
    new_event->next = 0;
    new_event->prev = 0;

    unsigned long flag = disable_IRQ();
    if (timeout_queue_head == 0) {
        timeout_queue_head = new_event;
        timeout_queue_tail = new_event;
        core_timer_enable();
        set_expired_time(duration);
    }
    else {
        unsigned long timeout = new_event->register_time + new_event->duration;
        timerNode *cur = timeout_queue_head;
        while (cur) {
            if ((cur->register_time + cur->duration) > timeout)
                break;
            cur = cur->next;
        }

        if (cur == nullptr) { // cur 在尾巴 
            new_event->prev = timeout_queue_tail;
            timeout_queue_tail->next = new_event;
            timeout_queue_tail = new_event;
        }
        else if (cur->prev == nullptr) { // cur 在頭
            new_event->next = cur;
            (timeout_queue_head)->prev = new_event;
            timeout_queue_head = new_event;
            set_expired_time(duration);
        }
        else { // cur 在中間
            new_event->next = cur;
            new_event->prev = cur->prev;
            (cur->prev)->next = new_event;
            cur->prev = new_event;
        }
    }
    restore_IRQ(flag);
}


void add_timer_ms(timer_callback callback, void *message, unsigned long ms) {
    // uart_send_str("[Info] ========== add_timer_ms() ==========\n");
    timerNode *newNode = (timerNode *)alloc_byte(sizeof(timerNode)); // 開一個空間給 newNode
    
    newNode->callback = callback; // 給 function 和 parameter (message)
    newNode->arg = message;

    unsigned long curr_time, cntfrq;
    asm volatile("mrs %0, cntpct_el0" : "=r"(curr_time));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(cntfrq));
    newNode->expired_tick = curr_time + (ms / 1000) * cntfrq; // 算出 newNode 絕對時間 (tick) 放到 time
    
    unsigned long tmp = disable_IRQ();
    
    if(timerHeadNode == nullptr){ // queue 為空
        newNode->prev = nullptr;
        newNode->next = nullptr;

        timerHeadNode = newNode;
        // uart_send_str("[Debug] \n");
        // print_timer_list();
        asm volatile("msr cntp_cval_el0, %0" :: "r"(newNode->expired_tick)); // newNode 是頭，所以要更新core timer
        enable_timer_interrupt();
    }
    else if(newNode->expired_tick < timerHeadNode->expired_tick){ // newNode 當頭
        timerHeadNode->prev = newNode;

        newNode->prev = nullptr;
        newNode->next = timerHeadNode;

        timerHeadNode = newNode; 
        asm volatile("msr cntp_cval_el0, %0" :: "r"(newNode->expired_tick));
        enable_timer_interrupt();
    }
    else{
        timerNode *curr = timerHeadNode;

        // 找到 curr : 最後一個 time 比 newNode 還小(前面)的，可能是尾巴
        while((curr->next != nullptr) &&  
              (curr->next->expired_tick < newNode->expired_tick)) curr = curr->next;

        if (curr->next != nullptr) curr->next->prev = newNode; // 若 newNode 不是尾巴，要反接回去

        newNode->next = curr->next; // 處理剩下的 link
        newNode->prev = curr;
        curr->next = newNode;
    }
    restore_IRQ(tmp);
}

void add_timer_sec(timer_callback callback, void *message, unsigned long seconds){
  
    timerNode *newNode = (timerNode *)alloc_byte(sizeof(timerNode)); // 開一個空間給 newNode

    newNode->callback = callback; // 給 function 和 parameter (message)
    newNode->arg = message;

    unsigned long curr_time, cntfrq;
    asm volatile("mrs %0, cntpct_el0" : "=r"(curr_time));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(cntfrq));
    newNode->expired_tick = curr_time + seconds * cntfrq; // 算出 newNode 絕對時間 (tick) 放到 time

    unsigned long tmp = disable_IRQ();
    
    if(timerHeadNode == nullptr){ // queue 為空
        newNode->prev = nullptr;
        newNode->next = nullptr;

        timerHeadNode = newNode;
        asm volatile("msr cntp_cval_el0, %0" :: "r"(newNode->expired_tick)); // newNode 是頭，所以要更新core timer
        enable_timer_interrupt();
    }
    else if(newNode->expired_tick < timerHeadNode->expired_tick){ // newNode 當頭
        timerHeadNode->prev = newNode;

        newNode->prev = nullptr;
        newNode->next = timerHeadNode;

        timerHeadNode = newNode; 
        asm volatile("msr cntp_cval_el0, %0" :: "r"(newNode->expired_tick));
        enable_timer_interrupt();
    }
    else{
        timerNode *curr = timerHeadNode;

        // 找到 curr : 最後一個 time 比 newNode 還小(前面)的，可能是尾巴
        while((curr->next != nullptr) &&  
              (curr->next->expired_tick < newNode->expired_tick)) curr = curr->next;

        if (curr->next != nullptr) curr->next->prev = newNode; // 若 newNode 不是尾巴，要反接回去

        newNode->next = curr->next; // 處理剩下的 link
        newNode->prev = curr;
        curr->next = newNode;
    }
    restore_IRQ(tmp);
}


void add_timer_tick(timer_callback callback, void *message, unsigned long tick){
    // uart_send_str("[Info] ===== add_timer_tick() =====\n");
    timerNode *newNode = (timerNode *)alloc_byte(sizeof(timerNode)); // 開一個空間給 newNode

    newNode->callback = callback; // 給 function 和 parameter (message)
    newNode->arg = message;

    unsigned long curr_time, cntfrq;
    asm volatile("mrs %0, cntpct_el0" : "=r"(curr_time));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(cntfrq));
    newNode->expired_tick = curr_time + tick; // 算出 newNode 絕對時間 (tick)
    // uart_send_uint(newNode->time);
    // uart_send_str("\n");
    unsigned long tmp = disable_IRQ(); // disable_interrupt();
    
    if(timerHeadNode == nullptr){ // queue 為空
        newNode->prev = nullptr;
        newNode->next = nullptr;

        timerHeadNode = newNode;
        asm volatile("msr cntp_cval_el0, %0" :: "r"(newNode->expired_tick)); // newNode 是頭，所以要更新core timer
        enable_timer_interrupt();
    }
    else if(newNode->expired_tick < timerHeadNode->expired_tick){ // newNode 當頭
        timerHeadNode->prev = newNode;

        newNode->prev = nullptr;
        newNode->next = timerHeadNode;

        timerHeadNode = newNode; 
        asm volatile("msr cntp_cval_el0, %0" :: "r"(newNode->expired_tick));
        enable_timer_interrupt();
    }
    else{
        timerNode *curr = timerHeadNode;

        // 找到 curr : 最後一個 time 比 newNode 還小(前面)的，可能是尾巴
        while((curr->next != nullptr) &&  
              (curr->next->expired_tick < newNode->expired_tick)) curr = curr->next;

        if (curr->next != nullptr) curr->next->prev = newNode; // 若 newNode 不是尾巴，要反接回去

        newNode->next = curr->next; // 處理剩下的 link
        newNode->prev = curr;
        curr->next = newNode;
    }
    restore_IRQ(tmp); // enable_interrupt();
}



void send_message(void *message){
    unsigned long curr_time, cntfrq;
    asm volatile("mrs %0, cntpct_el0" : "=r"(curr_time));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(cntfrq));
    uart_send_str("\n");
    uart_send_str("[Info] Timeout interrupt callback\n");
    uart_send_str("[Info] message : ");
    uart_send_str((char*)message);
    uart_send_str(", current time is : ");
    uart_send_uint(curr_time / cntfrq);
    uart_send_str(" sec");
    uart_send_str("\n");
}


void setTimeout(char *message, unsigned long second){
  unsigned int len = strlen(message) + 1;
  char *mes_carry = (char *)alloc_byte(len); // 因為非同步，所以參數要用 malloc 存一份
  strcpy(mes_carry, message);
  add_timer_sec(send_message, mes_carry, second);
}








void timer_handler() {
    // uart_send_string("[Info] Enter timer handler\n");
    unsigned long current_time = get_current_msec();
    timerNode *cur_event = timeout_queue_head;
    timerNode *next_event = cur_event->next;
    if (next_event) {
        next_event->prev = 0;
        timeout_queue_head = next_event;
        set_expired_time(next_event->register_time + next_event->duration - current_time);
    }
    else{
        timeout_queue_head = timeout_queue_tail = 0;
        core_timer_disable();
    }

    if (cur_event->callback == (timer_callback)&schedule) {
        add_timer((timer_callback)schedule, nullptr, MS(SCHE_CYCLE));
        enable_interrupt();
        // free(cur_event);
        schedule();
        // disable_interrupt();
    }
    else if (cur_event->callback)
    {
        cur_event->callback(cur_event->arg);
    }
    free(cur_event);
}

// void timer_handler() {
//     // uart_send_string("[Info] Enter timer handler\n");
//     unsigned long curr_tick = read_sysreg(cntpct_el0);
//     unsigned long frq = read_sysreg(cntfrq_el0);
    
//     unsigned long current_time = get_current_msec();
//     timerNode *currNode = timerHeadNode;
//     timerNode *nextNode = currNode->next;
//     if (nextNode != nullptr)
//     {
//         nextNode->prev = nullptr;
//         timerHeadNode = nextNode;
//         write_sysreg(cntp_cval_el0, nextNode->expired_tick);
//         // set_expired_time(next_event->register_time + next_event->duration - current_time);
//     }
//     else
//     {
//         // timeout_queue_head = timeout_queue_tail = 0;
//         timerHeadNode = nullptr;
//         core_timer_disable();
//     }

//     if (currNode->callback == (timer_callback)&schedule)
//     {
//         ((thread_t*)get_current())->resche = 1; // set_resched(current_time);
//         // add_timer((timer_callback)schedule, nullptr, MS(SCHE_CYCLE));
//         add_timer_tick(schedule, nullptr, frq>>5);
//         enable_interrupt();
//         // free(cur_event);
//         schedule();
//         // disable_interrupt();
//     }
//     else if (currNode->callback)
//     {
//         currNode->callback(currNode->arg);
//     }
//     free(currNode);
// }


