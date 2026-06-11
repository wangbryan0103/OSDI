#ifndef TASK_H
#define TASK_H





typedef void (*task_callback)(void *arg); // 通常 interrupt handler 不用 arg 

typedef struct task{
    int priority; // 數字越小，越優先
    void (*callback)(void *); 
    void *arg;
    struct task* prev;
    struct task* next;
} taskNode;



extern taskNode *taskHeadNode;
extern taskNode *taskTailNode;

int add_task(task_callback callback, void *arg, int priority);
taskNode* dequeue_task();
int task_queue_empty();
void run_all_task();

#endif 

