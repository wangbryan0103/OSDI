#ifndef EXCEPTION_H
#define EXCEPTION_H
#include "mmu.h"



#define IRQ_PENDING1      ((volatile unsigned int*) p2v(MMIO_BASE + 0xB204)) // p.112
#define ENABLE_IRQS1      ((volatile unsigned int*) p2v(MMIO_BASE + 0xB210)) // p.112
#define DISABLE_IRQS1     ((volatile unsigned int*) p2v(MMIO_BASE + 0xB21c)) // p.112

// p.16
// 11	Local timer	BCM2836 的本地 timer（不是 generic timer）
// 10	AXI interrupt	只有 Core 0 有效，其他 core 讀到 0
// 9	PMU interrupt	Performance Monitor Unit 中斷（例如 event counting）
// 8	GPU interrupt	GPU 發出的中斷，同時間只能給一個 core（任選）
// 7	Mailbox 3	    多核心間通訊：Mailbox 3
// 6	Mailbox 2	    Mailbox 2
// 5	Mailbox 1	    Mailbox 1
// 4	Mailbox 0	    Mailbox 0
// 3	CNTVIRQ	Virtual Timer 中斷（cntv_*）
// 2	CNTHPIRQ	    Hypervisor Timer 中斷（cnthp_*）
// 1	CNTPNSIRQ	    Non-secure Physical Timer 中斷（cntp_*）→ 最常用
// 0	CNTPSIRQ	    Secure Physical Timer 中斷
#define CORE0_INTERRUPT_SOURCE p2v(0x40000060)


#include "uart.h"
extern char read_buffer[BUFFER_MAX_SIZE];
extern char write_buffer[BUFFER_MAX_SIZE];
extern int read_begin, read_end;
extern int write_begin, write_end;


void enable_interrupt();     
void disable_interrupt();    


void enable_TX_interrupt();  
void disable_TX_interrupt(); 

void enable_RX_interrupt();
void disable_RX_interrupt();

int RX_FIFO_not_empty();     
int TX_FIFO_empty();         

void enable_uart_interrupt();
void disable_uart_interrupt();

void timer_IRQ_handler();
void delay(unsigned long sec);

void back_to_userprog();




unsigned long disable_IRQ();
void restore_IRQ(unsigned long flag);
#endif