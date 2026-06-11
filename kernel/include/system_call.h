#ifndef SYSCALL_H
#define SYSCALL_H

#define num_syscalls 19
#define SIG_KILL 9

typedef struct TrapFrame {
    unsigned long gregs[31];     // x0 - x30
    unsigned long sp_el0;       
    unsigned long elr_el1;      // return PC
    unsigned long spsr_el1;     // saved state
} TrapFrame_t;


void sys_getpid(TrapFrame_t *tf);
void sys_uartrecv(TrapFrame_t *tf); 
void sys_uartwrite(TrapFrame_t *tf); 
void sys_exec(TrapFrame_t *tf);
void sys_fork(TrapFrame_t *tf);
void sys_exit(TrapFrame_t *tf);
void sys_mbox_call(TrapFrame_t *tf);
void sys_kill(TrapFrame_t* tf);

void sys_signal(TrapFrame_t *tf);
void sys_mmap(TrapFrame_t* tf);

typedef void (*syscall_t)(TrapFrame_t *);


extern syscall_t syscall_table[num_syscalls];


#endif