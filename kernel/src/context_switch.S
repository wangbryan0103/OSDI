

// 0000	EL0t : EL0 + 使用 SP_EL0
// 0100	EL1t : EL1 + 使用 SP_EL0
// 0101	EL1h : EL1 + 使用 SP_EL1
// 1000	EL2t : EL2 + 使用 SP_EL0
// 1001	EL2h : EL2 + 使用 SP_EL2

.global _from_el2_to_el1
_from_el2_to_el1:
    mov x0, (1 << 31) // EL1 用 aarch64 (64 bits)
    msr hcr_el2, x0   
    
    mov x0, 0x3c5    // 0b 0011 1100 0101 -> 禁用 + EL1h
    msr spsr_el2, x0   

	msr elr_el2, lr   // 設定 return EL1 的 address
    eret              // return to EL1


.globl _get_el
_get_el:
   mrs x0, CurrentEL
   lsr x0, x0, #2
   ret



.global switch_to
switch_to:
    stp x19, x20, [x0, 16 * 0]
    stp x21, x22, [x0, 16 * 1]
    stp x23, x24, [x0, 16 * 2]
    stp x25, x26, [x0, 16 * 3]
    stp x27, x28, [x0, 16 * 4]
    stp fp, lr, [x0, 16 * 5]
    // mrs x9, sp_el0
    mov x9, sp
    str x9, [x0, 16 * 6]

    ldp x19, x20, [x1, 16 * 0]
    ldp x21, x22, [x1, 16 * 1]
    ldp x23, x24, [x1, 16 * 2]
    ldp x25, x26, [x1, 16 * 3]
    ldp x27, x28, [x1, 16 * 4]
    ldp fp, lr, [x1, 16 * 5]
    ldr x9, [x1, 16 * 6]
    mov sp, x9
    // msr sp_el0,  x9
    msr tpidr_el1, x1

    dsb ish           // ensure write has completed
    msr ttbr0_el1, x2 // switch translation based address.
    tlbi vmalle1is    // invalidate all TLB entries
    dsb ish           // ensure completion of TLB invalidatation
    isb               // clear pipeline
    
    ret


.global get_current
get_current:
    mrs x0, tpidr_el1
    ret


.global back_to_userprog
back_to_userprog:
    ldp x0, x1, [sp, 16 * 16]
    msr elr_el1, x0
    msr spsr_el1, x1

    ldp x30, x0, [sp, 16 * 15]
    msr sp_el0, x0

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

