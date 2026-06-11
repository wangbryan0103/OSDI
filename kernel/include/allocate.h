#ifndef ALLOCATE_H
#define ALLOCATE_H

#include "mmu.h"

#define PAGE_BEGIN (unsigned long)p2v(0x0)
#define PAGE_END   (unsigned long)p2v(0x3C000000)
#define PAGE_SIZE  (unsigned long)0x1000 // page = 4KB
#define PAGE_COUNT ((PAGE_END - PAGE_BEGIN) / PAGE_SIZE)


typedef struct frameInfo_t{
    int  order;
    char state;
    int  free_chunk;
    int  chunk_order;
}frameInfo_t;


typedef struct Node_t{
    struct Node_t* prev;  
    struct Node_t* next;
} Node_t;

// extern Node_t* frameHead[MAX_PAGE_ORDER + 1];
// extern Node_t* chunkHead[MAX_CHUNK_ORDER + 1];

void* alloc_byte(unsigned int request_byte);
void free(void* ptr);
void buddy_init();
void frameHead_info();
void chunkHead_info();
void memory_reserve(unsigned long begin, unsigned long end);
void startup_alloc();
#endif
