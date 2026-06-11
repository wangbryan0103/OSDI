#ifndef MAILBOX_H
#define MAILBOX_H
#include "mmu.h"

#define MAILBOX_BASE    (MMIO_BASE + 0xb880) // spec, 這裡不能放 (volatile unsigned int*)
/*
如果用 #define MAILBOX_BASE (MMIO_BASE + 0xb880) 那麼 MAILBOX_BASE 只是個 整數常量 (unsigned int 地址)
後面如果要定義 #define MAILBOX_STATUS  ((volatile unsigned int*)(MAILBOX_BASE + 0x18)) 就會得到「從 MAILBOX_BASE 的整數值 + 0x18」這個地址，再轉成指標，這樣最終的「地址 = 基底 + 0x18 (bytes)」，符合硬體的暫存器定義。
但如果改成 #define MAILBOX_BASE ((volatile unsigned int*)(MMIO_BASE + 0xb880))，此時 MAILBOX_BASE 已經是一個指標，再寫 #define MAILBOX_STATUS (MAILBOX_BASE + 0x18)
C 語言的「指標 + 常數」是指「指標 + (常數 × 指標型別的大小)」也就是「(MAILBOX_BASE) + (0x18 * sizeof(unsigned int))」
若 sizeof(unsigned int)是 4 ，那麼實際偏移量就變成 0x18 * 4 = 0x60，因此取得的地址 = 基底 + 0x60，而不是原本的 基底 + 0x18。
*/
#define MAILBOX_READ    ((volatile unsigned int*)p2v(MAILBOX_BASE + 0x0 ))
#define MAILBOX_WRITE   ((volatile unsigned int*)p2v(MAILBOX_BASE + 0x20))
#define MAILBOX_STATUS  ((volatile unsigned int*)p2v(MAILBOX_BASE + 0x18))


#define MAILBOX_EMPTY       0x40000000
#define MAILBOX_FULL        0x80000000

#define REQUEST_CODE        0x00000000
#define REQUEST_SUCCEED     0x80000000
#define REQUEST_FAILED      0x80000001

#define TAG_REQUEST_CODE    0x00000000
#define TAG_REQUEST_SUCCEED 0x80000000
#define TAG_REQUEST_FAILED  0x80000001

#define TAGS_BOARD_REVISION 0x00010002
#define TAGS_ARM_MEMORY     0x00010005

#define END_TAG             0x00000000

// int mailbox_call(unsigned char channel, volatile unsigned int* mailbox);
unsigned int mailbox_call(unsigned char channel, volatile unsigned int *_mailbox);

unsigned int get_revision();
unsigned int get_memory_info();

#endif