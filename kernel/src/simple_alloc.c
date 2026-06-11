#include "simple_alloc.h"
#include "library.h"
#include "uart.h"
#include "mmu.h"

extern char _heap_begin;
extern char _heap_end;

// _heap_begin 是 存地址數字的地址(label) -> 取addr
static char* heap_ptr = &_heap_begin;

void* simple_malloc(unsigned long size) {
    
    align(&heap_ptr, 16);
    
    if( (unsigned long)heap_ptr + size > (unsigned long)&_heap_end){
        uart_send_str("[Error] simple_malloc : heap overflow\n");
        return nullptr;
    }
    char* alloc_ptr = heap_ptr;
    heap_ptr += size;
    return alloc_ptr; // heap 在 kerenl, 應該本來就是 VA
}
