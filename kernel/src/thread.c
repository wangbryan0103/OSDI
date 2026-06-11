#include "thread.h"
#include "allocate.h"
#include "library.h"
#include "exception.h"
#include "uart.h"
#include "exception.h"
#include "system_call.h"
#include "timer.h"


unsigned int thread_count = 0; // tid : 0 ~ 

thread_t run_queue; // Queue 用環狀 -> 需要頭
// thread_t* wait_queue;
// thread_t* stop_queue;


void print_thread(thread_t* thread) {
    // uart_send_str("[Info] ===== Thread =====\n"); 
    uart_send_str("tid : "); uart_send_int(thread->tid); uart_send_str(" | ");

    uart_send_str("state: ");
    switch (thread->state) {
        case INIT:   uart_send_str("I"); break;
        case RUN:     uart_send_str("R"); break;
        case WAIT:    uart_send_str("W"); break;
        case STOP:    uart_send_str("S"); break;
        default:      uart_send_str("X"); break;
    }

    uart_send_str(" | SP: "); uart_send_hex(thread->reg.sp);
    uart_send_str(" | LR: "); uart_send_hex(thread->reg.lr);

    uart_send_str(" | u_Stack: "); uart_send_hex((unsigned long)thread->user_stack_end);
    uart_send_str(" | k_Stack: "); uart_send_hex((unsigned long)thread->kernel_stack_end);

    uart_send_str(" | userProg: "); uart_send_hex((unsigned long)thread->user_prog);
    uart_send_str(" | userSize: ");uart_send_int(thread->user_prog_size);

    // uart_send_str(" | prev: T"); if (thread->prev) uart_send_int(thread->prev->tid); else uart_send_str("nullptr");
    // uart_send_str(" | next: T"); if (thread->next) uart_send_int(thread->next->tid); else uart_send_str("nullptr");

    uart_send_str(" | sig handler:"); if (thread->sig_handler) uart_send_hex((unsigned long)thread->sig_handler); else uart_send_str("nullptr");
    uart_send_str(" | sig num:"); uart_send_int(thread->sig_num);
    uart_send_str("\n");
}



void print_queue(thread_t *queue) {
    if (queue == nullptr) { uart_send_str("  EMPTY\n"); return; }
    thread_t *tmp = queue;
    do {
        print_thread(tmp);
        tmp = tmp->next;
    } while (tmp != queue);
}




void insert_head(thread_t *head, thread_t *v) { // 插在 head 下一個
    v->next = head->next;
    v->prev = head;
    head->next->prev = v;
    head->next = v;
}

void insert_tail(thread_t *head, thread_t *v) { // 插在 head 前一個
    v->next = head;
    v->prev = head->prev;
    head->prev->next = v;
    head->prev = v;
}

thread_t *remove_head(thread_t *head) {
    thread_t *ptr;
    ptr = head->next;
    head->next = head->next->next;
    head->next->prev = head;
    return ptr;
}

thread_t *remove_tail(thread_t *head) {
    thread_t *ptr;
    ptr = head->prev;
    head->prev = head->prev->prev;
    head->prev->next = head;
    return ptr;
}

int curr_count() {
    int count = 0;
    thread_t* curr = (thread_t*)get_current();
    thread_t* tmp = curr;
    while(tmp->next != curr) {
        count++;
        tmp = tmp->next;
    }
    return count;
}



void remove_tcb(thread_t* node) {
    thread_t *next, *prev;
    next = node->next;
    prev = node->prev;
    next->prev = prev;
    prev->next = next;
}

void kill_tcb(thread_t* target_thr) {
    unsigned long tmp = disable_IRQ();

    target_thr->state = STOP;
    remove_tcb(target_thr);
    restore_IRQ(tmp);
    schedule();
}

thread_t* find_tcb(int target_tid) {
    thread_t* tmp = &run_queue;
    while(tmp->tid != target_tid && tmp->next != &run_queue) tmp = tmp->next;
    if(tmp->tid == target_tid) return tmp;
    else return nullptr;
}

void add_tcb(thread_t* thr) {
    unsigned long tmp  = disable_IRQ();
    // thread_t* curr_thr = (thread_t*)get_current();
    insert_tail(&run_queue, thr);
    restore_IRQ(tmp);
}


thread_t* create_tcb() {
    thread_t* new_thr = alloc_byte(sizeof(thread_t));
    new_thr->reg.lr = 0;
    new_thr->reg.sp = 0;
    new_thr->reg.fp = 0;
    
    new_thr->kernel_stack_end = nullptr;
    new_thr->user_stack_end = nullptr;
    
    new_thr->user_prog = nullptr;
    new_thr->user_prog_size = 0;

    new_thr->tid = thread_count++;
    new_thr->state = INIT;

    new_thr->sig_handler = nullptr;
    new_thr->sig_stack = nullptr;
    new_thr->sig_userprog_tf = nullptr;
    new_thr->sig_num = -1;

    new_thr->PGD = nullptr;
    for(int i = 0; i < MAX_MMAP_REGION; i++) {
        new_thr->mmap_regions[i].valid = 0;
    }

    new_thr->cwd = rootfs->root;
    for (int i = 0; i < MAX_FDT; ++i) {
        new_thr->fdt[i] = NULL;
    }

    return new_thr;
}



void schedule() {
    
    thread_t* curr_thr = (thread_t*)get_current();
    
    unsigned long tmp = disable_IRQ();

    while(run_queue.next == &run_queue) { asm volatile("nop"); }
    thread_t* next_thr = run_queue.next;
    
    // uart_send_str("[Debug] schedule() : ");
    // uart_send_str("tid "); uart_send_int(curr_thr->tid); uart_send_str(" -> "); uart_send_int(next_thr->tid); uart_send_str("\n");
    
    remove_tcb(next_thr);
    insert_tail(&run_queue, next_thr);

    restore_IRQ(tmp);

    if(curr_thr == next_thr) return;
    
    switch_to(&curr_thr->reg, &next_thr->reg, (void*) v2p((unsigned long)next_thr->PGD));
}





thread_t* create_thread(void* func, void* arg) {
    // uart_send_str("[Debug] ========== create_thread() ==========\n");
    thread_t* new_thread = create_tcb();
    new_thread->kernel_stack_end = alloc_byte(STACK_SIZE);
    new_thread->state = RUN;
    new_thread->reg.lr = (unsigned long)func;
    new_thread->reg.sp = (unsigned long)(new_thread->kernel_stack_end 
                                        + STACK_SIZE
                                        - sizeof(TrapFrame_t));
    
    add_tcb(new_thread);
    return new_thread;
}



void thread_init() {
    // uart_send_str("[Debug] ========== thread_init() ==========\n");
    thread_t* init_thr = create_tcb();
    write_sysreg(tpidr_el1, init_thr);
    run_queue.prev = run_queue.next = &run_queue;
    __attribute__((unused)) thread_t* idle_thr = create_thread(idle, nullptr);
    // (void) idle_thr;
    
}



void idle(void) {
    // uart_send_str("[Debug] ========== idle() ==========\n");
    while(1) {
        // uart_send_str("[Debug] ========== idle() ==========\n");
        schedule();
        // kill_zombies();
    }
}


