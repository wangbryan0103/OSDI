#include "mmu.h"
.section ".text.boot"

.global dtb_addr
.global _start
_start: // mask 掉 core 0 以外的所有 core
    mrs x1, mpidr_el1 
    and x1, x1, #0xFF    
    cmp x1, #0
    beq core_zero

idle:
    wfe     
    b idle

core_zero:  
    ldr x9, =v2p(_stack_top) // stack symbol 因為 linker 變成 VA
                             // 轉成 PA 再存到 sp, 才能給 mmu init 前的 cpu 使用
    mov sp, x9
    // msr sp_el1, x9

    sub sp, sp, 16               
    str x0, [sp]             // 把 dtb_addr (是 PA) 存到 stack 
    
    ldr x1, =v2p(_bss_begin) // 同上, symbol 是 VA, mmu init 前要用 PA
    ldr x2, =v2p(_bss_end)
clear_bss:
    cmp x1, x2
    beq clear_bss_done
    str xzr, [x1], #8  
    b clear_bss

clear_bss_done:  
    bl exception_table_init
    bl mmu_init

exception_table_init:
    ldr x0, =_el1_exception_vector_table // mmu 已經開啟, exception table 位址已經是 VA
                                         // 但 pc 在下個 branch 之前還是原本 PA
                                         // 所以不能用 adr (只適用於近距離 branch)
                                         // 後來改掉了但在 VM 還是用 ldr 比較安全
    msr vbar_el1, x0
    bl _from_el2_to_el1



.global mmu_init
mmu_init:

// ----------------------------------------------------------------------------
// 1. 設定Translation Control Register (TCR_EL1) , p.7
// ----------------------------------------------------------------------------
// TCR_EL1 設定 Virtual Memory 的一些資訊 
// [5:0]	T0SZ	TTBR0 虛擬位址大小 = 64 - T0SZ
// [15:14]	TG0	    TTBR0 granule size (00=4KB, 01=64KB, 10=16KB)
// [23:16]	T1SZ	TTBR1 虛擬位址大小 = 64 - T1SZ
// [31:30]	TG1  	TTBR1 granule size (10=4KB, 11=64KB, 01=16KB) 
// [9:8]	IRGN0	TTBR0 Inner Cacheable
// [11:10]	ORGN0	TTBR0 Outer Cacheable
// [25:24]	IRGN1	TTBR1 Inner Cacheable
// [27:26]	ORGN1	TTBR1 Outer Cacheable
// [12] 	SH0 	Shareability for TTBR0
// [28] 	SH1 	Shareability for TTBR1
// 這裡設定 : 
//   - T0SZ = 64-48 = 16, 表示 TTBR0 的 vritual sapce 大小 = 2^(64-16) = 48bit VA
//   - T1SZ = 同上 (<<16)
//   - TG0 = 0b00 (<<14) ➔ TTBR0 是 4KB granule
//   - TG1 = 0b10 (<<30) ➔ TTBR1 是 4KB granule
//   - other : cache, shareability 全關
    ldr x0, =TCR_CONFIG_DEFAULT // (TCR_CONFIG_REGION_48bit | TCR_CONFIG_4KB)
    msr tcr_el1, x0


// ----------------------------------------------------------------------------
// 2. 設定 Memory Attribute Indirection Register (MAIR_EL1) , p.16
// ----------------------------------------------------------------------------
// MAIR_EL1 分成 8 個 byte slot (Attr0 ~ 7) 各自定義一種 memory attribute
// 之後 page descriptor 裡的 attribute index 欄位會對應到 這裡某個 slot
// 這裡設定 : 
//   - MAIR_IDX_DEVICE_nGnRnE  = 0 ➔ Attr0 = Device-nGnRnE (0b00000000)
//   - MAIR_IDX_NORMAL_NOCACHE = 1 ➔ Attr1 = Normal, non-cacheable (0b01000100)
//   - MAIR_EL1 = (Attr1 << 8) | (Attr0 << 0)
    ldr x0, =((MAIR_DEVICE_nGnRnE  << (MAIR_IDX_DEVICE_nGnRnE  * 8)) | \
              (MAIR_NORMAL_NOCACHE << (MAIR_IDX_NORMAL_NOCACHE * 8)))
    msr mair_el1, x0


// ----------------------------------------------------------------------------
// 3. 建立 Identity Mapping 的二級 page talbe (1GB block granule)
// ----------------------------------------------------------------------------
// 兩個 1 page 的 page talbe : PGD (level0) 和 PUD (level1), 放在固定 PA (PGD_BASE / PUD_BASE)
// PGD : 
//      1. 屬性 BOOT_PUD_ATTR = PD_TABLE
//      2. 第 0 個 entry 指向 "PUD page 的 PA (PUD_BASE) + BOOT_PGD_ATTR 屬性"
// PUD : 
//      1. 第 0,1 entry 各 map 一個 1GB block : 
//             a. entry0 ➔ 0x0000_0000–0x3FFF_FFFF
//             b. entry1 ➔ 0x4000_0000–0x7FFF_FFFF
//      2. 屬性 BOOT_PUD_ATTR = PD_ACCESS | (AttrIdx_Device<<2) | PD_BLOCK
//             a. PD_ACCESS (bit10)=1 ➔ AP[0]=1, 可讀寫
//             b. PD_BLOCK : block descriptor (1GB mapping)



    mov x0, PGD_BASE // 0x1000 (在 mmu.h)
    mov x1, PUD_BASE // 0x2000

    ldr x2, = BOOT_PGD_ATTR
    orr x2, x1, x2 // PGD_1 entry_0 = 下層 table PA + attribute
    str x2, [x0]

    ldr x2, = BOOT_PUD_ATTR
    
    mov x3, 0x00000000
    orr x3, x2, x3
    str x3, [x1] // PUD_1 entry_0 = block PA + attribute
    
    mov x3, 0x40000000
    orr x3, x2, x3
    str x3, [x1, 8] // PUD_1 entry_1 = block PA + attribute

    // msr ttbr0_el1, x0 
    msr ttbr1_el1, x0 // high level VA 對應到上面的 PGD
    mrs x2, sctlr_el1
    orr x2 , x2, 1
    msr ttbr0_el1, x0 // 因為 pc 不會隨 sctlr_el1 改變, 所以設定 sctlr_el1 前 ~ 下次 branch
                      // 需要 ttbr0 輔助 mapping (取 instruction 本質也是拿 address)
    msr sctlr_el1, x2 // 開啟 mmu
    
    

    ldr x9, =_stack_top // 開啟 mmu 後可以使用 VA 得到 sp
    sub sp, x9, #16
    ldr x9, [sp] // 拿前面 stack 存的 dtb_addr (PA)
    mov x1, 0
    movk x1, 0xFFFF, lsl #48
    adr x10, dtb_addr         // 這裡的 dtb_addr 是 "存 tdb_addr 的位址"
                              // 因為 symbol 在 data section 所以本來就是 VA
    orr x9, x9, x1            // 但 dtb_addr 本身要轉成 VA 才能給 mmu init 後的 cpu 使用
    // orr x10, x10, x1
    str x9, [x10]    
    add sp, sp, #16

    ldr x0, =main
    br x0
    b idle









.macro kernel_entry_el el
    sub sp, sp, 17 * 16
    stp x0, x1, [sp ,16 * 0]
    stp x2, x3, [sp ,16 * 1]
    stp x4, x5, [sp ,16 * 2]
    stp x6, x7, [sp ,16 * 3]
    stp x8, x9, [sp ,16 * 4]
    stp x10, x11, [sp ,16 * 5]
    stp x12, x13, [sp ,16 * 6]
    stp x14, x15, [sp ,16 * 7]
    stp x16, x17, [sp ,16 * 8]
    stp x18, x19, [sp ,16 * 9]
    stp x20, x21, [sp ,16 * 10]
    stp x22, x23, [sp ,16 * 11]
    stp x24, x25, [sp ,16 * 12]
    stp x26, x27, [sp ,16 * 13]
    stp x28, x29, [sp ,16 * 14]

    .if \el == 0
    mrs x0, sp_el0
    stp x30, x0, [sp, 16 * 15]
    .else
    str x30, [sp, 16 * 15]
    .endif

    mrs x0, elr_el1
    mrs x1, spsr_el1
    stp x0, x1, [sp, 16 * 16]

    mov x0, sp
.endm


.macro kernel_exit_el el
    ldp x0, x1, [sp, 16 * 16]
    msr elr_el1, x0
    msr spsr_el1, x1

    .if \el ==0
    ldp x30, x0, [sp, 16 * 15]
    msr sp_el0, x0
    .else
    ldr x30, [sp, 16 * 15]
    .endif

    ldp x28, x29, [sp ,16 * 14]
    ldp x26, x27, [sp ,16 * 13]
    ldp x24, x25, [sp ,16 * 12]
    ldp x22, x23, [sp ,16 * 11]
    ldp x20, x21, [sp ,16 * 10]
    ldp x18, x19, [sp ,16 * 9]
    ldp x16, x17, [sp ,16 * 8]
    ldp x14, x15, [sp ,16 * 7]
    ldp x12, x13, [sp ,16 * 6]
    ldp x10, x11, [sp ,16 * 5]
    ldp x8, x9, [sp ,16 * 4]
    ldp x6, x7, [sp ,16 * 3]
    ldp x4, x5, [sp ,16 * 2]
    ldp x2, x3, [sp ,16 * 1]
    ldp x0, x1, [sp ,16 * 0]
    add sp, sp, 17 * 16

    eret
.endm




.align 11                   // aligned to 0x800
.global _el1_exception_vector_table
_el1_exception_vector_table:    // 放到 vbar_el1 的 execption table
  
  // execption from current EL, using SP_EL0
  b exception_handler       
  .align 7                  // entry size is 0x80, .align will pad 0
  b exception_handler
  .align 7
  b exception_handler
  .align 7
  b exception_handler
  .align 7

  // execption from current EL, using SP_EL1 
  b exception_handler
  .align 7
  b _el1_curr_sp1_IRQ_entry
  .align 7
  b exception_handler
  .align 7
  b exception_handler
  .align 7

  // execption from lower EL, at least one is Arrch64
  b _el1_lower_64_sync_entry
  .align 7
  b _el1_lower_64_IRQ_entry
  .align 7
  b exception_handler
  .align 7
  b exception_handler
  .align 7

  // execption from lower EL, all are Arrch32
  b exception_handler
  .align 7
  b exception_handler
  .align 7
  b exception_handler
  .align 7
  b exception_handler
  .align 7




_el1_curr_sp1_IRQ_entry:     // uart
  kernel_entry_el 1
  bl el1_curr_sp1_IRQ_handler
  kernel_exit_el 1
  eret

_el1_lower_64_sync_entry: // user.bin 的 svc 0
  // bl uart_send_str
  kernel_entry_el 0
  bl el1_lower_64_sync_handler
  kernel_exit_el 0
  eret

_el1_lower_64_IRQ_entry: // cpu timer
  // bl uart_send_str
  kernel_entry_el 0
  bl el1_lower_64_IRQ_handler
  kernel_exit_el 0 
  eret


exception_handler:
  // bl uart_send_str
  // save_all
  // load_all
  eret


.section .data
dtb_addr: .quad 0 
