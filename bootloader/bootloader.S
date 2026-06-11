.global _start
.global dtb_addr

.section ".text.boot"
_start:
    mov x19, x0         // x0 取得 dtb address, 存在 x19 (callee-saved)
    ldr x9, =dtb_addr  
    str x19, [x9]

    mrs x9, mpidr_el1
    and x9, x9, #0xFF
    cbz x9, core_zero

halt:
    wfe
    b halt

core_zero:
    ldr x9, =_stack_top
    mov sp, x9

    ldr x9, =_bss_start
    ldr x10, =_bss_end
bss_clear:
    cmp x9, x10
    bge bss_clear_done
    str xzr, [x9], #8
    b bss_clear
bss_clear_done:   
    b relocate_bootloader

relocate_bootloader:
    ldr x9,  =_start
    ldr x10, =_end
    ldr x11, =0x60000

// 把 bootloader 從 0x80000 搬到 0x60000
relocate_loop:         
    cmp x9, x10
    bge relocate_done
    ldr x12, [x9], #8
    str x12, [x11], #8
    b relocate_loop

relocate_done:
    ldr x9,  =0x60000   // 新起點
    ldr x10, =_start    // 舊 _start
    ldr x11, =main      // 舊 main
    sub x10, x11, x10   // _start 到 main 的 offset
    add x9, x9, x10     // 新 main
    br x9               // 跳到 bootloader main



.section .data
dtb_addr: .quad 0  
