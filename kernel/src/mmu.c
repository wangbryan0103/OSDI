#include "mmu.h"
#include "allocate.h"
#include "uart.h"
#include "library.h"

// ===== register =====
// TTBR0_EL1 : 用於一般的低位(user/app) virtaul space 的 translation table
// TTBR1_EL1 : 用於高位 (通常是 kernel) virtual space 的 translation table
// TCR_EL1	 : 控制 virtual space size, granule size
// SCTLR_EL1 : 控制 kernel 設定, bit 0 是啟用 MMU 的位元
// ISB	     : 強制將 pipeline 中指令同步, 讓前面指令更動立即生效


// Attributes Used in this Lab
//   - Bits[54]   : The unprivileged execute-never bit, non-executable page frame for EL0 if set.
//   - Bits[53]   : The privileged execute-never bit, non-executable page frame for EL1 if set.
//   - Bits[47:n] : The physical address the entry point to. Note that the address should be aligned to Byte.
//   - Bits[10]   : The access flag, a page fault is generated if not set.
//   - Bits[7]    : 0 for read-write, 1 for read-only.
//   - Bits[6]    : 0 for only kernel access, 1 for user/kernel access.
//   - Bits[4:2]  : The index to MAIR.
//   - Bits[1:0]  : Specify the next level is a block/page, page table, or invalid.

void four_level_translation() {
    // uart_send_str("[Debug] ===== four_level_translation() =====\n");
    
    unsigned long* PMD_1 = (unsigned long*) p2v(PMD1_BASE);
    for(int i = 0; i < 512; i++) {
        unsigned long PTE = (unsigned long) alloc_byte(PAGE_SIZE);
        // uart_send_str("[Debug] PTE : "); uart_send_hex(PTE); uart_send_str("\n");
        PMD_1[i] = v2p(PTE) | PD_TABLE;
        unsigned long* PTE_ptr = (unsigned long*) PTE; // 轉成 (unsigned long*), 才能用 []
        
        
        for(int j = 0; j < 512; j++) {
            unsigned long PTE_entry;
            
            // PA | ACCESS | READ_WRITE | KERNEL_ONLY | PD+PAGE
            if (i < 504) PTE_entry = (PMD_GRANULE * i + PAGE_SIZE * j) | PD_ACCESS | (MAIR_IDX_NORMAL_NOCACHE << 2) | PD_PAGE;
            else         PTE_entry = (PMD_GRANULE * i + PAGE_SIZE * j) | PD_ACCESS | (MAIR_IDX_DEVICE_nGnRnE << 2) | PD_PAGE;
            // uart_send_str("[Debug] PTE entry : "); uart_send_hex(PTE_entry); uart_send_str("\n");
            
            PTE_ptr[j] = PTE_entry;
            // uart_send_str("[Debug] write done\n");
        }
    }
    
    unsigned long* PMD_2 = (unsigned long*) p2v(PMD2_BASE);
    for(int i = 0; i < 512; i++) {
        unsigned long PTE = (unsigned long) alloc_byte(PAGE_SIZE);
        PMD_2[i] = v2p(PTE) | PD_TABLE;
        unsigned long* PTE_ptr = (unsigned long*) PTE; 

        for(int j = 0; j < 512; j++) {
            unsigned long PTE_entry = (PUD_GRANULE + PMD_GRANULE * i + PAGE_SIZE * j) | PD_ACCESS | (MAIR_IDX_DEVICE_nGnRnE << 2) | PD_PAGE;
            PTE_ptr[j] = PTE_entry;
        }
    }

    unsigned long* PUD = (unsigned long*) p2v(PUD_BASE); // PUD 不再是指到 block, 改成指到 page table
    PUD[0] = PMD1_BASE | PD_TABLE;
    PUD[1] = PMD2_BASE | PD_TABLE;
}


unsigned long* walk(unsigned long* PGD, unsigned long VA) {
    // uart_send_str("[Debug] ===== walk() =====\n");
    unsigned long* curr_table = PGD;
    for(int level = 3; level > 0; level--) { // 走三層
        unsigned long index = ( (VA >> (level * 9 + 12)) & 0x1FF );
        // uart_send_str("[Debug] level : "); uart_send_hex(level); uart_send_str(" | index : "); uart_send_hex(index); uart_send_str("\n"); 
        if((void*)curr_table[index] == 0) {
            void* new_page = alloc_byte(PAGE_SIZE);
            // uart_send_str("[Debug] new page : "); uart_send_hex(new_page); uart_send_str("\n"); 
            memset(new_page, 0, PAGE_SIZE);
            curr_table[index] = v2p((unsigned long)new_page) | PD_TABLE; // 中間走到的都是指到 page table
        }
        curr_table = (unsigned long*) p2v((curr_table[index] & (~0b111))); // 篩掉 LSB 3 bits 
                                                                           // align 1 個 page
        // curr_table = (unsigned long*) p2v(curr_table[index] & ~0xFFFUL); 
    }

    unsigned long PTE_index = (VA >> 12) & 0x1FF;
    return &curr_table[PTE_index];
}

void mappage(unsigned long* PGD, unsigned long VA, unsigned long PA, unsigned long attr) {
    // uart_send_str("[Debug] ===== mappage() =====\n");
    unsigned long* PTE_entry = walk(PGD, VA);
    if (PTE_entry == nullptr) {
        uart_send_str("[Error] cant find PTE entry\n");
        return;
    }
    // if ((*PTE_entry & 0b11) != 0b00){//(*PTE_entry & 0b11) != 0b11) {
    //     uart_send_str("[Error] PTE entry : bit 0/1 are not 00\n");
    //     return;
    // }
    
    *PTE_entry = PA | attr | PD_ACCESS | (MAIR_IDX_NORMAL_NOCACHE << 2) | PD_PAGE;  
    
    asm volatile("dsb ish");
    asm volatile("tlbi vmalle1is");
    asm volatile("dsb ish");
    asm volatile("isb");
}


void map_peripheral(unsigned long *pgd) {
    for (unsigned long i = 0x3C000000; i < 0x3F000000; i += PAGE_SIZE) {
        mappage(pgd, i, i, PD_USR_ACCESS);
    }
}



// void free_all_page_table(unsigned long* PGD_VA) {

//     free_PT(PGD_VA, 3);                 // 從 PGD 開始清
//     memset(PGD_VA, 0, PAGE_SIZE);   // PGD 清 0
//     free((void *)v2p((unsigned long)PGD_VA));  // 釋放 PGD 空間
// }

// void free_PT(unsigned long *table, int level) {
//     for (int i = 0; i < 512; ++i) {
//         unsigned long PTE = table[i];
//         if ((PTE & 3UL) == 0)         
//             continue;

//         if ((PTE & 3UL) == PD_TABLE && level > 0) {
//             unsigned long *next =
//                 (unsigned long *)p2v((PTE & ~0xFFFUL)); 
//             free_PT(next, level - 1);       // 先把下一層清掉
//             free((void *)(PTE & ~0xFFFUL));         // free child-table 
//             table[i] = 0;
//         }
//         else if ((PTE & 3UL) == PD_PAGE && level == 0) {
//             // 如果想free program / stack 的 pysical page
//             // free_page((void *)(pte & ~0xFFFUL));      
//             table[i] = 0;
//         }
//     }
// }