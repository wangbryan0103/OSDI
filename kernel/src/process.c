#include "process.h"
#include "ramdisk.h"

#include "allocate.h"
#include "library.h"

#include "thread.h"
#include "uart.h"
#include "system_call.h"
#include "exception.h"
#include "mmu.h"
#include "initramfs.h"

// ====================================================================================================
//                                      user program
// ====================================================================================================

// 用當前 tcb 執行 user program, 第一次轉到 user program 不用存 greg
// void first_to_userprog() {
//     uart_send_str("[Info] ========== first_to_userprog() ==========\n");

//     thread_t* curr_thr = (thread_t*)get_current();

//     asm volatile("msr elr_el1, %0    \n" ::"r"(curr_thr->user_prog)); // 設定要從 kernel 回到 user program 
    
//     asm volatile("mov x0, 0  \n");
//     asm volatile("msr spsr_el1, x0   \n"); //設定 user program 的 state

//     asm volatile("msr sp_el0, %0    \n" ::"r"((char *)curr_thr->user_stack_end 
//                                                       + STACK_SIZE));    // 設定 user stack
    
//     asm volatile("mov sp, %0    \n" ::"r"(curr_thr->kernel_stack_end 
//                                           + STACK_SIZE ));// - sizeof(TrapFrame_t))); // 設定 kernel stack
    
//     asm volatile("eret   \n");
// }
void first_to_userprog() {
    // uart_send_str("[Info] ========== first_to_userprog() ==========\n");
    asm volatile (
        "mov x0, #0\n"
        "mov x1, 0xFFFFFFFFF000\n"
        "mov x9, 0x0\n"
        "msr spsr_el1, x9\n" // daif = 0, interrupts enabled
        "msr elr_el1, x0\n" // set the entry point
        "msr sp_el0, x1\n"  // set the stack pointer
        "eret\n"
    );
}


void create_userprog(char* filename) {
    uart_send_str("[Info] ========== create_userprog() ==========\n");
    cpio_file_t file = get_file(filename);
    uart_send_str("[Info] user prog name : "); uart_send_str(file.name); uart_send_str("\n");
    uart_send_str("[Info] user prog size : "); uart_send_int(file.size); uart_send_str("\n");
    uart_send_str("[Info] user prog addr : "); uart_send_hex((unsigned long)file.data); uart_send_str("\n");
    
    
    thread_t* prog_thr = create_thread(first_to_userprog, nullptr);
    prog_thr->user_stack_end = alloc_byte(STACK_SIZE);
    memset(prog_thr->user_stack_end, 0, STACK_SIZE);

    prog_thr->PGD = alloc_byte(PAGE_SIZE);
    memset(prog_thr->PGD, 0, PAGE_SIZE);
    uart_send_str("[Debug] begin\n");
    for(int i = 0; i < 4; i++) {
        mappage(prog_thr->PGD,
                0xFFFFFFFFB000 + PAGE_SIZE * i, 
                (unsigned long) v2p(prog_thr->user_stack_end + PAGE_SIZE * i),
                PD_USR_ACCESS);
    }
    uart_send_str("[Debug] end\n");
    prog_thr->user_prog_size = file.size;
    prog_thr->user_prog = alloc_byte(file.size);
    memcpy(prog_thr->user_prog, file.data, file.size);
    for(int i = 0; i < prog_thr->user_prog_size; i += PAGE_SIZE) {
        mappage(prog_thr->PGD,
                i, 
                (unsigned long) v2p((prog_thr->user_prog + i)),
                PD_USR_ACCESS);
    }
    map_peripheral(prog_thr->PGD);
    return;
}



void create_vfs_userprog(char* filename) {
    // uart_send_str("[Debug] ========== create_vfs_userprog() ==========\n");
    
    int user_size = -1;
    struct file* user_prog = nullptr;
    if(vfs_open(filename, 0, &user_prog) != 0) { uart_send_str("[Error] create_vfs_userprog : user program not fount\n"); return; }
    user_size = ((initramfs_internal_t*)user_prog->vnode->internal)->size;
    
    void* align_user_prog = alloc_byte(user_size);
    // uart_send_str("user prog size : "); uart_send_int(user_size); uart_send_str("\n");
    // uart_send_str("align user prog : "); uart_send_hex(align_user_prog); uart_send_str("\n");

    if (align_user_prog == nullptr) { uart_send_str("[Error] allocate user prog FAIL\n"); return ; }

    // uart_send_str("user prog name : "); uart_send_str(((initramfs_internal_t *)user_prog->vnode->internal)->name); uart_send_str("\n");
    // uart_send_str("user prog content : "); uart_send_hex(((initramfs_internal_t *)user_prog->vnode->internal)->content); uart_send_str("\n");
    // uart_send_str("user prog f_ops : "); uart_send_int(user_prog->f_pos); uart_send_str("\n");
    
    int legal_read_len = vfs_read(user_prog, align_user_prog, user_size);
    if (legal_read_len != user_size) {
        uart_send_str("[Error] Failed to read user program\n");
        uart_send_int(legal_read_len);
        uart_send_str("\n");
        uart_send_int(user_size);
        uart_send_str("\n");
        return;
    }

    vfs_close(user_prog);

    
    thread_t* prog_thr = create_thread(first_to_userprog, nullptr);
    prog_thr->user_stack_end = alloc_byte(STACK_SIZE);
    memset(prog_thr->user_stack_end, 0, STACK_SIZE);

    prog_thr->PGD = alloc_byte(PAGE_SIZE);
    memset(prog_thr->PGD, 0, PAGE_SIZE);
    
    for(int i = 0; i < 4; i++) {
        mappage(prog_thr->PGD,
                0xFFFFFFFFB000 + PAGE_SIZE * i, 
                (unsigned long) v2p(prog_thr->user_stack_end + PAGE_SIZE * i),
                PD_USR_ACCESS);
    }
    
    prog_thr->user_prog_size = user_size;
    prog_thr->user_prog = alloc_byte(user_size);
    memcpy(prog_thr->user_prog, align_user_prog, user_size);
    for(int i = 0; i < prog_thr->user_prog_size; i += PAGE_SIZE) {
        mappage(prog_thr->PGD,
                i, 
                (unsigned long) v2p((prog_thr->user_prog + i)),
                PD_USR_ACCESS);
    }
    map_peripheral(prog_thr->PGD);
    return;
}


// ====================================================================================================
//                                  exec
// ====================================================================================================

// =========================== old version ===========================
// void replace_userprog(void *prog, unsigned long prog_size) {
//     thread_t* curr_thr = (thread_t*)get_current();

//     memset(curr_thr->user_stack_end, 0, STACK_SIZE); // 清空 user stack

//     free(curr_thr->user_prog); // 更新 user program
//     curr_thr->user_prog = prog;
//     curr_thr->user_prog_size = prog_size;

//     TrapFrame_t *new_tf = (TrapFrame_t *)((char *)curr_thr->kernel_stack_end 
//                                                   + STACK_SIZE);// - sizeof(TrapFrame_t)); // 清空 trapframe
//     memset(new_tf, 0, sizeof(TrapFrame_t));

    
//     new_tf->sp_el0 = (unsigned long)(curr_thr->user_stack_end 
//                                      + STACK_SIZE);// - 0x10); // 更新 user sp
// }
// =========================== old version ===========================

void replace_userprog(void *new_prog, unsigned long new_prog_size) {
    
    thread_t *curr_thr = (thread_t *)get_current();
    memset(curr_thr->user_stack_end, 0, STACK_SIZE); // 清空 user stack
    
    // free_page_table(curr_thr->PGD);
    // curr_thr->PGD = alloc_byte(PAGE_SIZE);

    // memset(curr_thr->PGD, 0, PAGE_SIZE);

    free(curr_thr->user_prog);
    curr_thr->user_prog = new_prog;
    curr_thr->user_prog_size = new_prog_size;


    TrapFrame_t *new_tf = (TrapFrame_t *)(curr_thr->kernel_stack_end + STACK_SIZE - sizeof(TrapFrame_t));
    memset(new_tf, 0, sizeof(TrapFrame_t));

    
    for (unsigned long i = 0; i < new_prog_size; i += PAGE_SIZE) {
        mappage(curr_thr->PGD, 
                i, 
                v2p((unsigned long)curr_thr->user_prog + i), 
                PD_USR_ACCESS);
    }
    // for(unsigned long i = 0; i < 4; i++) {
    //     mappage(curr_thr->PGD, 
    //             0xFFFFFFFFB000 + i * PAGE_SIZE, 
    //             v2p((unsigned long)curr_thr->user_stack_end + i * PAGE_SIZE), 
    //             PD_USR_ACCESS);
    // }

    map_peripheral(curr_thr->PGD);

    asm volatile(
        "dsb ish\n"              // 等待所有页表写操作完成
        "tlbi vmalle1is\n"       // invalidate all EL1 stage-1 TLB entries
        "dsb ish\n"              // 确保 TLB invalid 完毕
        "isb\n"                  // 确保后面指令执行前看新的页表
        ::: "memory"
    );

    // new_tf->elr_el1 = 0;                           // user return 
    // new_tf->sp_el0  = 0xFFFFFFFFB000 + STACK_SIZE; // user stack point 指到 VA 的 user stack top
    // new_tf->spsr_el1 = 0;
}






int exec(char *path, char *argv[]) {
    cpio_file_t file = get_file(path);
    
    if(file.size == -1) { uart_send_str("[Error] load file FAIL\n"); while(1){;} }
    
    void *new_userprog = alloc_byte(file.size);
    if(new_userprog == nullptr) { uart_send_str("[Error] allocate new program FAIL\n"); while(1){;} }
    memcpy(new_userprog, file.data, file.size);

    replace_userprog(new_userprog, file.size);

    first_to_userprog();
    return 0;
}

int exec_vfs(char *path, char *argv[]) {

    int user_size = -1;
    struct file* user_prog = nullptr;
    if(vfs_open(path, 0, &user_prog) != 0) { uart_send_str("[Error] create_vfs_userprog : user program not fount\n"); return -1; }
    user_size = ((initramfs_internal_t*)user_prog->vnode->internal)->size;
    
    void* align_user_prog = alloc_byte(user_size);


    if (align_user_prog == nullptr) { uart_send_str("[Error] allocate user prog FAIL\n"); return -1; }

    
    int legal_read_len = vfs_read(user_prog, align_user_prog, user_size);
    if (legal_read_len != user_size) { uart_send_str("[Error]read user prog FAIL : "); uart_send_int(legal_read_len); uart_send_str(" != "); uart_send_int(user_size); uart_send_str("\n"); return -1; }

    vfs_close(user_prog);

    
    if(legal_read_len == -1) { uart_send_str("[Error] load file FAIL\n"); while(1){;} }
    
    void *new_userprog = alloc_byte(legal_read_len);
    if(new_userprog == nullptr) { uart_send_str("[Error] allocate new program FAIL\n"); while(1){;} }
    memcpy(new_userprog, align_user_prog, legal_read_len);

    replace_userprog(new_userprog, legal_read_len);

    first_to_userprog();
    return 0;
}






// ====================================================================================================
//                                          fork
// ====================================================================================================
int fork(TrapFrame_t* parent_tf) {
    
    unsigned long tmp = disable_IRQ();

    thread_t* child_thr = alloc_byte(sizeof(thread_t));
    
    
    thread_t* curr_thr = (thread_t*)get_current();

    // *child_thr = *curr_thr;
    memcpy(child_thr, curr_thr, sizeof(thread_t)); // 先複製整個 curr_thr 給 child_thr

    child_thr->tid = thread_count++; // 改 tid


    child_thr->PGD = alloc_byte(PAGE_SIZE); // child 有自己的 PGD
    memset(child_thr->PGD, 0, PAGE_SIZE);

    
    child_thr->user_stack_end = alloc_byte(STACK_SIZE);
    if(child_thr->user_stack_end == nullptr) { uart_send_str("[Error] allocate user stack FAIL\n"); while(1){;} }
    memcpy(child_thr->user_stack_end, curr_thr->user_stack_end, STACK_SIZE);
    
    for(int i = 0; i < 4; i++) {
        mappage(child_thr->PGD, 
                0xFFFFFFFFB000 + i * PAGE_SIZE, 
                v2p((unsigned long)child_thr->user_stack_end + i * PAGE_SIZE), 
                PD_USR_ACCESS);
    }


    child_thr->kernel_stack_end = alloc_byte(STACK_SIZE);
    if(child_thr->kernel_stack_end == nullptr) { uart_send_str("[Error] allocate kernel stack FAIL\n"); while(1){;} }
    TrapFrame_t* child_tf =  (TrapFrame_t *)(((unsigned long)child_thr->kernel_stack_end
                                                            + STACK_SIZE)
                                                            - sizeof(TrapFrame_t));
    memcpy(child_tf, parent_tf, sizeof(TrapFrame_t));


    child_thr->user_prog = alloc_byte(curr_thr->user_prog_size);
    if(child_thr->user_prog == nullptr) { uart_send_str("[Error] allocate user program FAIL\n"); while(1){;} }
    memcpy(child_thr->user_prog, curr_thr->user_prog, curr_thr->user_prog_size);
    
    for(int i = 0; i < child_thr->user_prog_size; i += PAGE_SIZE) {
        mappage(child_thr->PGD, 
                i,
                v2p((unsigned long)child_thr->user_prog + i),
                PD_USR_ACCESS);
    }

    map_peripheral(child_thr->PGD);

    child_thr->reg.sp = (unsigned long)child_tf;
    child_thr->reg.lr = (unsigned long)back_to_userprog;

    // 有 virtual memory 之後, parent / child 的 user space 是同一組 VA (program : 0x0, stack : 0xFFFF_FFFF_B000)
    
    // child_tf->gregs[30] = (unsigned long)child_thr->user_prog     
    //                                         + (parent_tf->gregs[30] - (unsigned long)curr_thr->user_prog);
    // child_tf->sp_el0    = (unsigned long)child_thr->user_stack_end 
    //                                         + (parent_tf->sp_el0    - (unsigned long)curr_thr->user_stack_end);
    // child_tf->elr_el1   = (unsigned long)child_thr->user_prog      
    //                                         + (parent_tf->elr_el1   - (unsigned long)curr_thr->user_prog);
    child_tf->gregs[0] = 0;


    child_thr->sig_handler = curr_thr->sig_handler;
    child_thr->sig_num = curr_thr->sig_num;
    
    child_thr->sig_userprog_tf = alloc_byte(sizeof(TrapFrame_t));
    memcpy(child_thr->sig_userprog_tf, curr_thr->sig_userprog_tf, sizeof(TrapFrame_t));
    
    child_thr->sig_stack = alloc_byte(STACK_SIZE);
    memcpy(child_thr->sig_stack, curr_thr->sig_stack, STACK_SIZE);
    
    
    add_tcb(child_thr);

    restore_IRQ(tmp);

    return child_thr->tid;
}

