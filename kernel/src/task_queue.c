
#include "task_queue.h"
#include "exception.h" 
#include "library.h"
#include "allocate.h"

taskNode *taskHeadNode = nullptr;
taskNode *taskTailNode = nullptr;



int add_task(task_callback callback, void* arg, int priority){
    
    taskNode* newNode = (taskNode*)alloc_byte(sizeof(taskNode));

    newNode->priority = priority; // 給參數
    newNode->callback = callback;
    newNode->arg = arg;

    if(taskHeadNode == nullptr){ // queue 是空 -> newNode 當 head, tail
        taskHeadNode = newNode;
        newNode->prev = nullptr;
        newNode->next = nullptr;
        taskTailNode = newNode;
    }
    else if(newNode->priority <= taskHeadNode->priority){
        taskHeadNode->prev = newNode;

        newNode->prev = nullptr;
        newNode->next = taskHeadNode;
    }
    else{
        taskNode *curr = taskHeadNode;

        // 找到 curr : 最後一個 priority 比 newNode 還小(前面)的，可能是尾巴
        while((curr->next != nullptr) && 
              (curr->next->priority < priority)) curr = curr->next; // 要改成 <= ?

        if (curr->next != nullptr) curr->next->prev = newNode; // 若 newNode 不是尾巴，要反接回去
        
        newNode->next = curr->next; 
        newNode->prev = curr;
        curr->next = newNode;
    }
    return 1;
}


// 取出佇列中最高優先的任務（即 head）
taskNode *dequeue_task(){

    if(taskHeadNode == nullptr) return nullptr; // queue 沒有 task -> 直接 return

    taskNode * temp = taskHeadNode;
    temp->prev = nullptr;
    temp->next = nullptr; 
    taskNode * curr = taskHeadNode->next; // queue 有 task -> 需要找新的 head
    
    if(curr != nullptr){ // 有第二個 task -> 刪掉 prev link (會被 pop 出去)
        curr->prev = nullptr; 
        taskHeadNode = curr;
    }
    else{               // 沒第二個 task
        taskHeadNode = nullptr;
    }
    return temp;
}


int task_queue_empty() { return taskHeadNode == nullptr; }

// 做所有 task
void run_all_task() {
    while (!task_queue_empty()){

        taskNode *task = dequeue_task();

        if(task != nullptr){ // && task->callback
            enable_interrupt(); // 允許 nested interrupt
            task->callback(task->arg);
            disable_interrupt();
        }
    }
}

