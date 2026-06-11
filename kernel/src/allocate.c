#include "library.h"
#include "uart.h"
#include "allocate.h"
#include "simple_alloc.h"
#include "mmu.h"

extern char _kernel_begin;
extern char _kernel_end;

extern char* RAMDISK_BASE;
extern char* RAMDISK_END;



#define MAX_PAGE_ORDER  (unsigned int)7

#define MAX_CHUNK_ORDER (unsigned int)7  
#define CHUNK_SIZE      (unsigned int)16 // 16 -> 32 -> 64 -> ... -> 1024 bytes

#define FREE      1
#define USED      2
#define RESERVE   3
#define DIVIDE    4
#define NO_COUNT -1

// frameInfo_t frameInfo[PAGE_COUNT];
frameInfo_t* frameInfo = nullptr;

Node_t* frameHead[MAX_PAGE_ORDER + 1];
Node_t* chunkHead[MAX_CHUNK_ORDER + 1];



void frameHead_info() {
    uart_send_str("\n[Info] Frame Info :\n");

    for (int i = 0; i <= MAX_PAGE_ORDER; ++i) {
        uart_send_str("    Frame Order [");
        uart_send_int(i);
        uart_send_str("] : ");

        Node_t* p = frameHead[i];
        int count = 0;

        if (p == nullptr) {
            uart_send_str("nullptr\n");
            continue;
        }

        while (p && count < 3) {
            uart_send_hex((unsigned long)p);
            if (p->next && count < 2) uart_send_str(" -> ");
            p = p->next;
            count++;
        }
        if (p != nullptr) uart_send_str(" -> ...");
        while(p != nullptr) {
            p = p->next;
            count++;
        }
        uart_send_str("  (total : ");
        uart_send_uint(count);
        uart_send_str(")\n");
    }
}


void chunkHead_info() {
    uart_send_str("\n[Info] Chunk Info :\n");

    for (int i = 0; i <= MAX_CHUNK_ORDER; ++i) {
        uart_send_str("   Chunk Order [");
        uart_send_int(i);
        uart_send_str("] : ");

        Node_t* p = chunkHead[i];
        unsigned int count = 0;

        if (p == nullptr) {
            uart_send_str("nullptr\n");
            continue;
        }

        while (p && count < 3) {
            uart_send_hex((unsigned long)p);
            if (p->next && count < 2) uart_send_str(" -> ");
            p = p->next;
            count++;
        }
        if (p != nullptr) uart_send_str(" -> ...");
        while(p != nullptr) {
            p = p->next;
            count++;
        }
        uart_send_str("  (total : ");
        uart_send_uint(count);
        uart_send_str(")\n");
    }
}


unsigned long order2size(unsigned int order) { return PAGE_SIZE * (1 << order); }
unsigned int addr2index(void* addr) { return (((unsigned long)addr - PAGE_BEGIN) / PAGE_SIZE); }
void* index2addr(unsigned int index) { return (void*)(PAGE_BEGIN + index * PAGE_SIZE); }


unsigned int page2order(unsigned int pages) {
    unsigned int order = 0;
    if (pages == 0) return 0;  // 通常不該傳 0，但保護一下

    while ((1U << order) < pages) { // 找最小的 2^order >= pages
        order++;
    }
    return order;
}


void push_order(Node_t** head_ptr, Node_t* node) {
    // uart_send_str("[Info] push_order()\n");
    node->prev = nullptr;
    if ((*head_ptr) == nullptr) {
        node->next = nullptr;
        (*head_ptr) = node;
    }
    else{
        (*head_ptr)->prev = node;
        node->next = (*head_ptr);
        (*head_ptr) = node; 
    }
}


Node_t* pop_order(Node_t** head_ptr) {
    if ((*head_ptr) == nullptr) return nullptr;
    else if ((*head_ptr)->next == nullptr) { // list 只有一個 node
        Node_t* tmp = (*head_ptr);
        tmp->next = nullptr;
        (*head_ptr) = nullptr;
        return tmp;
    }
    else{   // list 不止一個 node
        Node_t* tmp = (*head_ptr);
        (*head_ptr) = (*head_ptr)->next;
        (*head_ptr)->prev = nullptr;
        return tmp;
    }
}


void remove_node(Node_t** head, Node_t* target_ptr) {
    if (head == nullptr || *head == nullptr) return;
    if (target_ptr->prev == nullptr && *head != target_ptr && target_ptr->next == nullptr) {
        uart_send_str("[Error] remove_node : chunk not in list, skip\n");
        return;
    }

    // if (target_index >= PAGE_COUNT) {
    //     uart_send_str("[Error] remove_node : invalid index\n");
    //     return;
    // }
    // Node_t* target_ptr = (Node_t*)index2addr(target_index);

    if (target_ptr->prev != nullptr) target_ptr->prev->next = target_ptr->next;
    if (target_ptr->next != nullptr) target_ptr->next->prev = target_ptr->prev;

    if (*head == target_ptr) *head = target_ptr->next;
    
    target_ptr->prev = nullptr;
    target_ptr->next = nullptr;

    // // ========== previous version ==========
    // Node_t* prev = nullptr;
    // Node_t* curr = *head;

    // while (curr) {
    //     if (addr2index(curr) == target_index) { // 找到要刪的 node
    //         if (prev) prev->next = curr->next; // curr 非 head (有前一個) -> 補洞
    //         else *head = curr->next; // curr 是 head (沒前一個) -> head 給下一位
    //         curr->next = nullptr; // curr 被刪掉 -> link 設為 nullptr
    //         curr->prev = nullptr;
    //         return;
    //     }
    //     prev = curr;        // 當前 curr 是下次 prev
    //     curr = curr->next;
    // }
}



void buddy_init() {
    uart_send_str("[Info] buddy init start\n");
    for(int i = 0; i <= MAX_PAGE_ORDER ; ++i) frameHead[i] = nullptr;
    for (int i = 0; i <= MAX_CHUNK_ORDER; ++i) chunkHead[i]  = nullptr;

    for(int i = 0; i < PAGE_COUNT; ++i) {
        if (frameInfo[i].state != RESERVE) {
            frameInfo[i].state       = USED; // 先把全部 RESERVE 外的都變 USED
            frameInfo[i].order       = -1; 
            frameInfo[i].free_chunk  = 0;
            frameInfo[i].chunk_order = -1;
        }
    }

    // // ========== 先都丟到最大的 order ========== 
    // unsigned long max_block_size = (1 << MAX_PAGE_ORDER);
    // for(int i = 0; i < PAGE_COUNT; i += max_block_size) {
    //     frameInfo[i].state = FREE;
    //     frameInfo[i].order = MAX_PAGE_ORDER;
    //     push_order(&frameHead[MAX_PAGE_ORDER], (Node_t*)(PAGE_BEGIN + i * PAGE_SIZE));
    // }


    // uart_send_str("[Debug] frameHead[0] : ");uart_send_hex(&frameInfo[0]);uart_send_str("\n");    
    // uart_send_str("[Debug] 1\n");
    for(unsigned int index = 0; index < PAGE_COUNT; ++index) { // ========== 都丟到最"小"的 order ========== 
        if(frameInfo[index].state == USED) {
            frameInfo[index].state = FREE;
            frameInfo[index].order = 0;
            // uart_send_str("[Debug] 2\n");
            push_order(&frameHead[0], (Node_t*)(PAGE_BEGIN + index * PAGE_SIZE));
            // uart_send_str("[Debug] 3\n");
        }
    }

    for(unsigned int order = 0; order < MAX_PAGE_ORDER; ++order) {
        unsigned int block_size = (1 << order);

        for(unsigned int index = 0; index + block_size < PAGE_COUNT; index += 2 * block_size) {
            unsigned int left_index  = index;
            unsigned int right_index = index + block_size;

            if (frameInfo[left_index].state == FREE && frameInfo[left_index].order == order &&
                frameInfo[right_index].state == FREE && frameInfo[right_index].order == order) {

                remove_node(&frameHead[order], (Node_t*)index2addr(left_index));
                remove_node(&frameHead[order], (Node_t*)index2addr(right_index));

                frameInfo[left_index].state = FREE;      
                frameInfo[left_index].order = order + 1; // 標記合併後的 block（用較小 index）

                frameInfo[right_index].state = USED;  // 不是有效 block 開頭了

                push_order(&frameHead[order + 1], (Node_t*)index2addr(left_index)); // push 合併後的 block
            }
        }
    }
    uart_send_str("[Info] buddy init success\n");
}


void split_frame(int target_order, int request_order) {
    Node_t* target = pop_order(&frameHead[target_order]);

    // ========== demo ==========
    // uart_send_str("[Info] Remove Block : \"");
    // uart_send_hex((unsigned long)target);
    // uart_send_str("\" from order \"");
    // uart_send_uint(target_order);
    // uart_send_str("\" list\n");
    // ==========================

    if (target == nullptr) {
        uart_send_str("[Error] split_frame : null target\n");
        return;
    }
    
    for(int i = target_order; i > request_order; --i) { // 大回到小 order
        Node_t* right_half = (Node_t*)((char*)target + order2size(i-1)); // 拿右半當作小一號的 (free block 作為 meatadata)
        push_order(&frameHead[i-1], right_half);
        
        // ========== demo ==========
        // uart_send_str("[Info] Add Block : \"");
        // uart_send_hex((unsigned long)((char*)target + order2size(i-1)));
        // uart_send_str("\" to order \"");
        // uart_send_uint(target_order);
        // uart_send_str("\" list\n");
        // ==========================

        frameInfo[addr2index(right_half)].state = FREE;
        frameInfo[addr2index(right_half)].order = (i - 1);
        // frameHead_info();
    }
    push_order(&frameHead[request_order], target);

    // ========== demo ==========
    // uart_send_str("[Info] Add Block : \"");
    // uart_send_hex((unsigned long)target);
    // uart_send_str("\" to order \"");
    // uart_send_uint(request_order);
    // uart_send_str("\" list\n");
    // ==========================

    frameInfo[addr2index(target)].state = FREE; // target 等等被拿走，但目前是 free，先放回去
    frameInfo[addr2index(target)].order = request_order;
}


void* alloc_page(unsigned int request_page) {
    // uart_send_str("[Info] allocate page : ");
    // uart_send_uint(request_page);
    // uart_send_str(" pages | ");
    // uart_send_uint(page2order(request_page));
    // uart_send_str("order\n");

    if (request_page == 0) request_page = 1;
    unsigned int request_order = 0; 
    while ((1 << request_order) < request_page && request_order <= MAX_PAGE_ORDER) {
        ++request_order;
    }
    if (request_order > MAX_PAGE_ORDER) return nullptr; // 要求空間太大了
    
    if (frameHead[request_order] == nullptr) {                        // 當前這個 order list 沒有可以分配的
        for(int i = request_order + 1; i <= MAX_PAGE_ORDER; ++i) { // 先找剛好大一點的做 split，split 完就有 request_order 可用了
            if (frameHead[i] != nullptr) {
                split_frame(i, request_order);
                break;
            }
        }
    }
    if (frameHead[request_order] == nullptr) return nullptr; // 應該一定非空
    Node_t* alloc_ptr = pop_order(&frameHead[request_order]);

    // ========== demo ==========
    // uart_send_str("[Info] Remove Block : \"");
    // uart_send_hex((unsigned long)alloc_ptr);
    // uart_send_str("\" from order \"");
    // uart_send_uint(request_order);
    // uart_send_str("\" list\n");
    // ==========================

    frameInfo[addr2index(alloc_ptr)].state = USED;
    frameInfo[addr2index(alloc_ptr)].order = request_order;
    return alloc_ptr;
}


void free_page(void* page_ptr) {
    if (page_ptr == nullptr || ((unsigned long)page_ptr % PAGE_SIZE) != 0) {
        uart_send_str("[Error] free_page : Invalid free pointer\n");
        return;
    }

    unsigned int index = addr2index(page_ptr);
    unsigned int curr_order = frameInfo[index].order;
    
    if (frameInfo[index].state == FREE) {
        uart_send_str("[Error] free_page : Page already free\n");
        return;
    }

    if (frameInfo[index].state == RESERVE) {
        uart_send_str("[Error] free_page : try to free a RESERVE page\n");
        return;
    }
    frameInfo[index].state = FREE;

    while (curr_order <= MAX_PAGE_ORDER) {

        unsigned int buddy_index = index ^ (1 << curr_order); // buddy 的兩個 index 只有第 order 的 bit 不一樣
        if (buddy_index >= PAGE_COUNT) break;

        if (frameInfo[buddy_index].state != FREE || 
            frameInfo[buddy_index].order != curr_order) { // buddy 要是 free 且 order 一樣才能 merge
            break; 
        }

        // ========== merge ==========
        remove_node(&frameHead[curr_order], (Node_t*)index2addr(buddy_index)); // 刪掉 buddy 在 list 中的 node

        index = (buddy_index < index) ? buddy_index : index; // merge 後選小的當 index -> 從頭看是否可 merge
        curr_order++;
        frameInfo[index].order = curr_order; 
        frameInfo[index].state = FREE;
        // 這裡先不用 push, 有更新 index 和 order, state
    }
    push_order(&frameHead[curr_order], (Node_t*)((char*)PAGE_BEGIN + index * PAGE_SIZE)); 

    // ========== demo ==========
    // uart_send_str("[Info] Add Block : \"");
    // uart_send_hex((unsigned long)((char*)PAGE_BEGIN + index * PAGE_SIZE));
    // uart_send_str("\" to order \"");
    // uart_send_uint(curr_order);
    // uart_send_str("\" list\n");
    // ==========================
}



void page_to_chunk(void* page_ptr, unsigned int chunk_order) {

    unsigned int chunk_size  = (CHUNK_SIZE << chunk_order);
    unsigned int chunk_count = PAGE_SIZE / chunk_size;
    unsigned int index       = addr2index(page_ptr);

    frameInfo[index].state       = DIVIDE;
    frameInfo[index].chunk_order = chunk_order;
    frameInfo[index].free_chunk  = chunk_count;  // 只是先拆，還沒任何 chunk 被使用

    for (int i = 0; i < chunk_count; ++i) {
        Node_t* chunk_ptr = (Node_t*)((char*)page_ptr + i * chunk_size); // chunk 也用 metadata 存
        push_order(&chunkHead[chunk_order], chunk_ptr);

        // ========== demo ==========
        // uart_send_str("[Info] Add Chunk : \"");
        // uart_send_hex((unsigned long)chunk_ptr);
        // uart_send_str("\" to order \"");
        // uart_send_uint(chunk_order);
        // uart_send_str("\" list\n");
        // ==========================
    }
}

void* alloc_chunk(unsigned int request_byte) {
    
    
    unsigned int chunk_order = 0;
    while ((CHUNK_SIZE << chunk_order) < request_byte && chunk_order < MAX_CHUNK_ORDER) { // 找要多大的 chunk order
        chunk_order++;
    }
    // uart_send_str("[Info] [Chunk] allocate chunk with order : ");
    // uart_send_uint(chunk_order);
    // uart_send_str("\n");

    if (chunk_order > MAX_CHUNK_ORDER) return nullptr; // 要求空間太大

    if (chunkHead[chunk_order] == nullptr) {  // 若該 order 沒 chunk -> 用一個 page 換一堆 chunk
        void* page_ptr = alloc_page(1);
        if (page_ptr == nullptr) return nullptr;
        page_to_chunk(page_ptr, chunk_order);
    }

    Node_t* chunk_ptr = pop_order(&chunkHead[chunk_order]); // 從對應 order 的 list 取一個 chunk 出來

    // ========== demo ==========
    // uart_send_str("[Info] [Chunk] Remove Chunk : \"");
    // uart_send_hex((unsigned long)chunk_ptr);
    // uart_send_str("\" from order \"");
    // uart_send_uint(chunk_order);
    // uart_send_str("\" list\n");
    // ==========================

    if (chunk_ptr == nullptr) return nullptr;

    unsigned int index = addr2index((void*)((unsigned long)chunk_ptr & ~(PAGE_SIZE - 1))); // ~(0xFFF) = 0xFF~FF000
    frameInfo[index].free_chunk -= 1;
    return chunk_ptr;
}




void free_chunk(void* chunk_ptr) {
    if (chunk_ptr == nullptr) return;
    
    unsigned long page_ptr = (unsigned long)chunk_ptr & ~(PAGE_SIZE - 1); // 找到對應的 page 媽媽
    unsigned int index = addr2index((void*)page_ptr);
    
    if (index >= PAGE_COUNT) {
        uart_send_str("[Error] free_chunk : invalid page index\n");
        return;
    }
    // uart_send_str("===== Debug =====\n");
    // uart_send_int((int)frameInfo[index].state);
    // uart_send_str("\n");
    // uart_send_int(frameInfo[index].chunk_order);
    // uart_send_str("\n");
    if (frameInfo[index].state != DIVIDE || frameInfo[index].chunk_order < 0) {
        uart_send_str("[Error] free_chunk : invalid chunk state\n");
        return;
    }

    unsigned int chunk_order = frameInfo[index].chunk_order;
    unsigned int chunk_size  = CHUNK_SIZE << chunk_order;
    unsigned int chunk_count = PAGE_SIZE / chunk_size;

    if ((unsigned long)chunk_ptr % chunk_size != 0) {
        uart_send_str("[Error] free_chunk: chunk not aligned\n");
        return;
    }

    
    push_order(&chunkHead[chunk_order], (Node_t*)chunk_ptr);

    // ========== demo ==========
    // uart_send_str("[Info] Add Chunk : \"");
    // uart_send_hex((unsigned long)chunk_ptr);
    // uart_send_str("\" to order \"");
    // uart_send_uint(chunk_order);
    // uart_send_str("\" list\n");
    // ==========================

    frameInfo[index].free_chunk += 1;

    if (frameInfo[index].free_chunk == chunk_count) {
        
        for (int i = 0; i < chunk_count; ++i) {
            Node_t* chunk_ptr = (Node_t*)(page_ptr + i * chunk_size);
            remove_node(&chunkHead[chunk_order], chunk_ptr); // 這需要一個支援 chunk 的版本
        }

        frameInfo[index].chunk_order = -1;

        free_page((void*)page_ptr);
    }

}


void free(void* ptr) {
    if (ptr == nullptr) {
        uart_send_str("[Error] free: null pointer\n");
        return;
    }
    
    unsigned long page_ptr = (unsigned long)ptr & ~(PAGE_SIZE - 1);
    unsigned int index = addr2index((void*)page_ptr);

    if (index >= PAGE_COUNT) {
        uart_send_str("[Error] free: invalid address range\n");
        return;
    }

    if(frameInfo[index].state == FREE) {
        uart_send_str("[Error] free : Page already free\n");
        return;
    }
    if (frameInfo[index].state == RESERVE) {
        uart_send_str("[Error] free : Try to free RESERVE page\n");
        return;
    }

    if (frameInfo[index].chunk_order == -1) {
        free_page(ptr);
    } else if (0 <= frameInfo[index].chunk_order && 
               frameInfo[index].chunk_order <= MAX_PAGE_ORDER){
        free_chunk(ptr);
    }
    // uart_send_str("[Info] free success\n");
    // uart_send_str("       address : ");
    // uart_send_hex((unsigned long)ptr);
    // uart_send_str("\n");
}


void* alloc_byte(unsigned int request_byte) {
    // uart_send_str("[Debug] === allloc_byte ===\n");
    if (request_byte == 0) return nullptr;

    if (request_byte <= (CHUNK_SIZE << MAX_CHUNK_ORDER)) {
        return alloc_chunk(request_byte);
    }
    else {
        unsigned int request_page = ((request_byte - 1) / PAGE_SIZE) + 1;
        if(request_page < (1 << MAX_PAGE_ORDER)) 
            return alloc_page(request_page);
        else {
            uart_send_str("[Error] request too much size\n");
            return nullptr;
        }
    }
}


void memory_reserve(unsigned long reserve_begin, unsigned long reserve_end) {
    
    reserve_begin = reserve_begin & ~(PAGE_SIZE - 1UL);                  
    reserve_end   = (reserve_end + PAGE_SIZE - 1UL) & ~(PAGE_SIZE - 1UL);

    for (int order = 0; order <= MAX_PAGE_ORDER; ++order) {
        Node_t* curr = frameHead[order];
        while (curr != nullptr) {

            unsigned long block_begin = (unsigned long)curr;
            unsigned long block_size = PAGE_SIZE * (1 << order);
            unsigned long block_end  = block_begin + block_size;
            
            if (!(block_end <= reserve_begin || (unsigned long)block_begin >= reserve_end)) {

                remove_node(&frameHead[order], (Node_t*)block_begin);

                unsigned long overlap_begin = (block_begin < reserve_begin) ? reserve_begin : block_begin; // 看重疊, 頭找大尾找小
                unsigned long overlap_end   = (block_end < reserve_end)     ? block_end     : reserve_end;
                
                for(unsigned long ptr = overlap_begin; ptr < overlap_end; ptr += PAGE_SIZE) {
                    unsigned int index = addr2index((void*)ptr);
                    frameInfo[index].state       = RESERVE;
                    frameInfo[index].order       = -1;
                    frameInfo[index].chunk_order = -1;
                }
 
                for (unsigned long ptr = block_begin; ptr < block_end; ptr += PAGE_SIZE) {
                    if (overlap_begin <= ptr && ptr < overlap_end) continue; // 跳過 reserve 的 page
                    unsigned int index = addr2index((void*)ptr);
                    frameInfo[index].state       = USED;
                    frameInfo[index].order       = 0;
                    free_page((void*)ptr);
                }
            }
            curr = curr->next;
        }
    }
    uart_send_str("[Info] memory reserve success : ");
    uart_send_hex(reserve_begin);
    uart_send_str(" to ");
    uart_send_hex(reserve_end);
    uart_send_str("\n");
}



void init_reserve(unsigned long reserve_begin, unsigned long reserve_end) {

    reserve_begin = reserve_begin & ~(PAGE_SIZE - 1UL);                  
    reserve_end   = (reserve_end + PAGE_SIZE - 1UL) & ~(PAGE_SIZE - 1UL);

    unsigned int index_beg = addr2index((void*)reserve_begin);
    unsigned int index_end = addr2index((void*)reserve_end);
    for(unsigned int index = index_beg; index < index_end; ++index) {
        frameInfo[index].state       = RESERVE;
        frameInfo[index].order       = -1;
        frameInfo[index].chunk_order = -1;
    }

    uart_send_str("[Info] memory reserve success : [");
    uart_send_hex(reserve_begin);
    uart_send_str(" , ");
    uart_send_hex(reserve_end);
    uart_send_str("]    page : [");
    uart_send_uint(index_beg);
    uart_send_str(" , ");
    uart_send_uint(index_end);
    uart_send_str("] \n");
}


void startup_alloc() {
    
    unsigned long frameInfo_size = sizeof(frameInfo_t) * PAGE_COUNT;
    frameInfo = (frameInfo_t*) simple_malloc(frameInfo_size);
    if (frameInfo == nullptr) {
        uart_send_str("[Error] startup_alloc : failed for frameInfo\n");
        return;
    }
    uart_send_str("[Info] FrameInfo : "); uart_send_hex((unsigned long)frameInfo); uart_send_str("\n");
    
    __attribute__((unused)) unsigned long frameInfo_begin = (unsigned long)frameInfo;
    __attribute__((unused)) unsigned long frameInfo_end   = frameInfo_begin + frameInfo_size;
    
    
    init_reserve(p2v(0x0), p2v(0x00001000)); // spin table
    init_reserve(p2v(0x1000), p2v(0x5000)); // page table : PGD, PUD, PMD
    
    // init_reserve(frameInfo_begin, frameInfo_end); // 應該不用，會在 kernel 裡

    init_reserve((unsigned long)&_kernel_begin, (unsigned long)&_kernel_end);
    init_reserve((unsigned long)RAMDISK_BASE, (unsigned long)RAMDISK_END);

    buddy_init(); 
}

