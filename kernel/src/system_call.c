#include "system_call.h"
#include "shell.h"
#include "thread.h"
#include "uart.h"
#include "ramdisk.h"
#include "allocate.h"
#include "process.h"
#include "mailbox.h"
#include "thread.h"
#include "exception.h"
#include "library.h"
#include "vfs.h"

// ====================================================================================================
//                                          normal system call
// ====================================================================================================

void sys_getpid(TrapFrame_t *tf) {
    // uart_send_str("[Info] ========== sys_getpid() ==========\n");
    // vfs_debug_print_tree();
    
    thread_t* curr_thr = (thread_t*)get_current();
    tf->gregs[0] = ((thread_t*)curr_thr)->tid;
}

void sys_uartrecv(TrapFrame_t *tf) {
    // uart_send_str("[Info] ===== sys_uartrecv() =====\n");
    char *buf = (char *)tf->gregs[0];
    int count = tf->gregs[1];
    for (int i = 0; i < count; i++)
    {
        buf[i] = uart_recv();
    }
    tf->gregs[0] = count;
}

void sys_uartwrite(TrapFrame_t *tf) {
    // uart_send_str("[Info] ===== sys_uartwrite() =====\n");
    char *buf = (char *)tf->gregs[0];
    int count = tf->gregs[1];
    for (int i = 0; i < count; i++) uart_send(buf[i]);
    tf->gregs[0] = count;
}

void sys_exec(TrapFrame_t *tf) {
    // uart_send_str("[Info] ========== sys_exec() ==========\n");
    char *name = (char *)tf->gregs[0];
    char **argv = (char **)tf->gregs[1];
    exec_vfs(name, argv);
}

void sys_fork(TrapFrame_t *tf) {
    // uart_send_str("[Info] ========== sys_fork() ==========\n");
    tf->gregs[0] = fork(tf);
}

void sys_exit(TrapFrame_t *tf) {
    // uart_send_str("[Info] ========== sys_exit() ==========\n");
    thread_t* curr_thr = (thread_t*)get_current();
    
    unsigned long tmp = disable_IRQ();
    curr_thr->state = STOP;
    remove_tcb(curr_thr);
    restore_IRQ(tmp);
}

void sys_mbox_call(TrapFrame_t *tf) {
    // uart_send_str("[Info] ========== sys_mbox_call() ==========\n");
    unsigned int channel = tf->gregs[0];
    thread_t* curr_thr = (thread_t*)get_current();
    unsigned int *mailbox = (unsigned int*) (tf->gregs[1] + ((unsigned long)curr_thr->user_stack_end - 0xFFFFFFFFB000));
    tf->gregs[0] = mailbox_call(channel, mailbox);
}

void sys_kill(TrapFrame_t* tf) {
    // uart_send_str("[Info] ========== sys_kill() ==========\n");
    int target_tid = tf->gregs[0];
    if(target_tid == 0) { uart_send_str("[Info] cannot kill thread 0\n"); return; }
    
    thread_t* curr_thr = (thread_t*)get_current();

    if(curr_thr->tid == target_tid) kill_tcb(curr_thr);
    else {
        thread_t* target_thr = find_tcb(target_tid);
        if(target_thr == nullptr) { uart_send_str("[Info] No such thread\n"); return; }
        kill_tcb(target_thr);
    }
}





// ====================================================================================================
//                                              signal 
// ====================================================================================================

void sig_return() {
    // uart_send_str("[Info] ===== sig_return() =====\n");
    asm volatile(
        "mov x8, 20\n"
        "svc 0\n");
}

void default_sig_handler(int target_tid) {
    // uart_send_str("[Info] ===== default_sig_handler() =====\n");
    thread_t* curr_thr = (thread_t*)get_current();

    if(curr_thr->tid == target_tid) kill_tcb(curr_thr);
    else {
        thread_t* target_thr = find_tcb(target_tid);
        if(target_thr == nullptr) { uart_send_str("[Info] No such thread\n"); return; }
        kill_tcb(target_thr);
    }
}

void sys_signal(TrapFrame_t *tf) {
    // uart_send_str("[Info] ========== sys_signal() ==========\n");
    int signo = tf->gregs[0];
    signal_handler_t handler = (signal_handler_t)tf->gregs[1];

    if (signo <= 0 || signo >= MAX_SIGNALS) { uart_send_str("[Error] sys_signal: Invalid signal number\n"); return; }
    thread_t* curr_thr = (thread_t*) get_current();
    curr_thr->sig_num     = signo;
    curr_thr->sig_handler = handler;
}

void sys_sigkill(TrapFrame_t* tf) {
    // uart_send_str("[Info] ========== sys_sigkill() ==========\n");
    int target_tid = tf->gregs[0];
    int signo      = tf->gregs[1]; // 9
    
    thread_t* target_thr = find_tcb(target_tid); // 先找到 tid 對應的 thread

    TrapFrame_t* target_tf = (TrapFrame_t*) ((unsigned long)target_thr->kernel_stack_end + STACK_SIZE); 

    if(SIG_KILL == signo) { // 看用 register handler 還是 default handler 
        
        target_thr->sig_userprog_tf = alloc_byte(sizeof(TrapFrame_t));
        memcpy(target_thr->sig_userprog_tf, target_tf, sizeof(TrapFrame_t));
        
        target_thr->sig_stack = alloc_byte(STACK_SIZE);
        target_tf->gregs[30] = (unsigned long)&sig_return;
        target_tf->elr_el1 = (unsigned long)(((thread_t*)get_current())->sig_handler);
        target_tf->sp_el0 = (unsigned long)target_thr->sig_stack + STACK_SIZE;// - 0x10;
    }
    else default_sig_handler(target_tid);
}

void sys_sigreturn(TrapFrame_t* tf) {
    // uart_send_str("[Info] ===== sys_sigreturn() =====\n");   
    thread_t* curr_thr = (thread_t*) get_current();
    memcpy(tf, curr_thr->sig_userprog_tf, sizeof(TrapFrame_t));
    unsigned long tmp = disable_IRQ();
    // free(curr_thr->sig_stack);
    // free(curr_thr->sig_userprog_tf);
    curr_thr->sig_userprog_tf = nullptr;
    curr_thr->sig_stack       = nullptr;
    curr_thr->sig_handler     = nullptr;
    curr_thr->sig_num = -1;
    restore_IRQ(tmp);
}




// ====================================================================================================
//                                              mmap  (not done)
// ====================================================================================================

#define PROT_NONE     0
#define PROT_READ     1
#define PROT_WRITE    2
#define PROT_EXEC     4

#define MAP_ANONYMOUS 0x20
#define MAP_POPULATE  0x8000

unsigned long get_attr_from_prot(int prot) {
    unsigned long attr = 0;

    // 基本類型：Normal memory, non-cacheable, page descriptor 
    attr |= (MAIR_IDX_NORMAL_NOCACHE << 2); // bits 4:2  
    attr |= PD_PAGE;                        // bits 1:0  = 11 
    attr |= PD_ACCESS;                      // bit 10 AF = 1  

    /* UXN / PXN */
    if (prot & PROT_EXEC) { // 允許 EL0 執行：UXN = 0 
        attr &= ~(1UL << 54); // 允許 EL1 執行：PXN = 0 (保持) 
    } else { // 禁止 EL0、EL1 執行 
        attr |=  (1UL << 54);   // UXN = 1 
        attr |=  (1UL << 53);   // PXN = 1 
    }

    // AP 權限 (bits 7:6) 
    if (prot & PROT_WRITE) { // 0b01 = EL0 RW / EL1 RW 
        attr |= (1UL << 6);           // bit6 = 1 , bit7 = 0 
    } else if (prot & PROT_READ) { // 0b11 = EL0 R / EL1 R (Read-only) 
        attr |= (1UL << 6) | (1UL << 7); // bit6=1, bit7=1 
    } else { // PROT_NONE → 0b00, EL0 無權存取 (kernel 仍可 RW)
    }
    return attr;
}

static void* sys_mmap_handler(void* addr, unsigned int len, int prot, int flags, int fd, int offset) {
    uart_send_str("[Debug] ===== sys_mmap_handler() =====\n");
    thread_t* thr = (thread_t*)get_current();

    // 向上補齊 len 為 PAGE_SIZE 倍
    len = (len + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    /* 選擇 VA 起點 */
    unsigned long base = (addr && (((unsigned long)addr % PAGE_SIZE) == 0)) ? (unsigned long)addr : 0x20000000UL;  // 自訂起始 hint 

    // 若 hint 與現有 region 重疊或 addr 不合法，就往上找
    int conflict;
    do {
        conflict = 0;
        for (int i = 0; i < MAX_MMAP_REGION; i++) {
            if (!thr->mmap_regions[i].valid) continue;
            unsigned long s = thr->mmap_regions[i].va_start;
            unsigned long e = s + thr->mmap_regions[i].length;
            if (base < e && (base + len) > s) {
                base += PAGE_SIZE;  // 碰撞就往後一個 page
                conflict = 1;
                break;
            }
        }
    } while(conflict || base == 0);

    for (int i = 0; i < MAX_MMAP_REGION; i++) {
        if (!thr->mmap_regions[i].valid) {
            thr->mmap_regions[i].va_start = base;
            thr->mmap_regions[i].length   = len;
            thr->mmap_regions[i].prot     = prot;
            thr->mmap_regions[i].flags    = flags;
            thr->mmap_regions[i].valid    = 1;
            break;
        }
    }
    // 先不管 MAP_POPULATE, 全部都立即分配並映射所有 page
    // if (flags & MAP_POPULATE) {
        unsigned long attr = get_attr_from_prot(prot);
        for (unsigned long va = base; va < base + len; va += PAGE_SIZE) {
            void* page = alloc_byte(PAGE_SIZE);
            memset(page, 0, PAGE_SIZE);
            mappage(thr->PGD, va, v2p((unsigned long)page), attr);
        }
    // }
    
    asm volatile("dsb ish");
    asm volatile("tlbi vmalle1is");
    asm volatile("dsb ish");
    asm volatile("isb");
    return (void*)base;
}

void sys_mmap(TrapFrame_t* tf) {
    void* addr         = (void*)tf->gregs[0];
    unsigned int len   = (unsigned int)tf->gregs[1];
    int prot           = (int)tf->gregs[2];
    int flags          = (int)tf->gregs[3];
    int fd             = (int)tf->gregs[4];
    int offset         = (int)tf->gregs[5];

    tf->gregs[0] = (unsigned long)sys_mmap_handler(addr, len, prot, flags, fd, offset);
}




// ====================================================================================================
//                                              vfs 
// ====================================================================================================


void sys_open(TrapFrame_t *tf) { // uart_send_str("[Debug] sys_open\n");
    char *pathname = (char *)tf->gregs[0];
    int flags      = tf->gregs[1];
    // uart_send_str("[Debug] pathname : "); uart_send_str(pathname); uart_send_str("\n");
    // uart_send_str("[Debug] flag : "); uart_send_int(flags); uart_send_str("\n");

    thread_t* curr_thr = (thread_t*) get_current();
    for (int i = 0; i < MAX_FDT; ++i) {
        if (curr_thr->fdt[i] == nullptr && // 找一個空個 fd 拿來開
            vfs_open(pathname, flags, &curr_thr->fdt[i]) == 0) { 
            tf->gregs[0] = i; 
            return;
        }
    }
    tf->gregs[0] = -1; 
}

void sys_close(TrapFrame_t *tf) { // uart_send_str("[Debug] sys_close\n");
    int fd = tf->gregs[0];

    thread_t* curr_thr = (thread_t*) get_current();
    if (fd < 0 || fd >= MAX_FDT || curr_thr->fdt[fd] == nullptr) { uart_send_str("[Error] fd is invalid\n"); tf->gregs[0] = -1; return; }

    if(vfs_close(curr_thr->fdt[fd]) != 0) { uart_send_str("[Error] close file FAIL\n"); tf->gregs[0] = -1; return; }
    curr_thr->fdt[fd] = nullptr; // 刪掉後要清 fd
    tf->gregs[0] = 0; 
}

void sys_write(TrapFrame_t *tf) { // uart_send_str("[Debug] sys_write\n");
    int fd           = tf->gregs[0];
    char *buf        = (char *)tf->gregs[1];
    unsigned int len = tf->gregs[2];

    thread_t* curr_thr = (thread_t*) get_current();
    if (fd < 0 || fd >= MAX_FDT || curr_thr->fdt[fd] == nullptr) { uart_send_str("[Error] fd is invalid\n"); tf->gregs[0] = -1;  return; }

    int write_count = vfs_write(curr_thr->fdt[fd], buf, len);
    if (write_count < 0) { uart_send_str("[Error] write FAIL\n"); tf->gregs[0] = -1;  return; }
    tf->gregs[0] = write_count; // 回傳 write size
}

void sys_read(TrapFrame_t *tf) { // uart_send_str("[Debug] sys_read\n");
    int fd           = tf->gregs[0];
    char *buf        = (char *)tf->gregs[1];
    unsigned int len = tf->gregs[2];

    thread_t* curr_thr = (thread_t*) get_current();
    if (fd < 0 || fd >= MAX_FDT || curr_thr->fdt[fd] == nullptr) { uart_send_str("[Error] fd is invalid\n"); tf->gregs[0] = -1; return; }

    int read_count = vfs_read(curr_thr->fdt[fd], buf, len);
    if (read_count < 0) { uart_send_str("[Error] read FAIL\n"); tf->gregs[0] = -1; return; }
    tf->gregs[0] = read_count; 
}

void sys_mkdir(TrapFrame_t *tf) { // uart_send_str("[Debug] sys_mkdir\n");
    char *pathname = (char *)tf->gregs[0];

    if (vfs_mkdir(pathname) != 0) {
        // uart_send_str("[Error]] Failed to create directory\n");
        tf->gregs[0] = -1;
        return;
    }
    tf->gregs[0] = 0; 
}

void sys_mount(TrapFrame_t *tf) { // uart_send_str("[Debug] sys_mount\n");
    char *target     = (char *)tf->gregs[1]; // where to mount
    char *filesystem = (char *)tf->gregs[2]; // file system name
    tf->gregs[0] = vfs_mount(target, filesystem); 
}

void sys_chdir(TrapFrame_t *tf) { // uart_send_str("[Debug] sys_chdir\n");
    char *pathname = (char *)tf->gregs[0];

    if (vfs_chdir(pathname) != 0) {
        uart_send_str("[Error] Directory not found\n");
        tf->gregs[0] = -1; 
        return;
    }

    tf->gregs[0] = 0;
}



syscall_t syscall_table[num_syscalls] = {
    [0]  = &sys_getpid,
    [1]  = &sys_uartrecv,
    [2]  = &sys_uartwrite,
    [3]  = &sys_exec,
    [4]  = &sys_fork,
    [5]  = &sys_exit,
    [6]  = &sys_mbox_call,
    [7]  = &sys_kill, 
    [8]  = &sys_signal,
    [9]  = &sys_sigkill,
    [10] = &sys_mmap,
    [11] = &sys_open,
    [12] = &sys_close,
    [13] = &sys_write,
    [14] = &sys_read,
    [15] = &sys_mkdir,
    [16] = &sys_mount,
    [17] = &sys_chdir,
    [18] = &sys_sigreturn,
};

