#ifndef THREAD_H
#define THREAD_H

#define STACK_SIZE (PAGE_SIZE * 4)

#define MAX_SIGNALS 16
#define SIGKILL 9  
#include "vfs.h"
typedef enum {
    INIT,
    RUN,
    WAIT,
    STOP,
} thread_state_t;


typedef struct Reg {
    unsigned long x19; unsigned long x20; 
    unsigned long x21; unsigned long x22; 
    unsigned long x23; unsigned long x24;
    unsigned long x25; unsigned long x26; 
    unsigned long x27; unsigned long x28;
    unsigned long fp;  unsigned long lr;  
    unsigned long sp;
} Reg_t;

typedef void (*signal_handler_t)(int);


typedef struct {
    unsigned long va_start;   // region start VA 
    unsigned long length;     // region length (bytes, page-aligned) 
    int prot;                 // protection flags 
    int flags;                // MAP_ANONYMOUS, MAP_POPULATE 
    int valid;                // 0 = free, 1 = used 
} mmap_region_t;


#define MAX_MMAP_REGION 16
#define MAX_FDT 16
typedef struct thread {
    Reg_t reg;
    
    char* kernel_stack_end;
    char* user_stack_end; 
    char *user_prog;
    unsigned int user_prog_size;
    
    int tid;                       
    thread_state_t state;  
    
    struct thread* prev;
    struct thread* next;
    char* arg;
    unsigned int arg_size;

    signal_handler_t sig_handler;
    int sig_num;
    struct Trapframe* sig_userprog_tf;
    char* sig_stack;

    unsigned long* PGD;
    
    mmap_region_t mmap_regions[MAX_MMAP_REGION];
    
    struct vnode* cwd;
    struct file  *fdt[MAX_FDT]; 

} thread_t;



extern thread_t run_queue;
extern unsigned int thread_count;

// assembly
extern void switch_to(void *prev, void *next, void *next_PGD);
extern void* get_current();

thread_t* create_thread(void* func, void* arg);
void schedule();
void thread_init();
void insert_tail(thread_t *head, thread_t *v);


void idle(void);
void print_queue(thread_t *queue);
void print_thread(thread_t* thread);

int curr_count();
void add_tcb(thread_t* thr);
void kill_tcb(thread_t* target_thr);
thread_t* find_tcb(int target_tid);
void remove_tcb(thread_t* node);


#endif