#ifndef UART_H
#define UART_H

#include "../../kernel/include/mmu.h"

#define MMIO_BASE 0x3F000000 // spec
#define GPIO_BASE 0x3F200000 // p.91 (guess)

#define GPFSEL1     ((volatile unsigned int*) p2v(GPIO_BASE + 0x04)) // p.90
#define GPPUD       ((volatile unsigned int*) p2v(GPIO_BASE + 0x94)) // p.91
#define GPPUDCLK0   ((volatile unsigned int*) p2v(GPIO_BASE + 0x98)) // p.91

#define AUX_ENABLE        ((volatile unsigned int*) p2v(GPIO_BASE + 0x15004)) // p.8
#define AUX_MU_CNTL_REG   ((volatile unsigned int*) p2v(GPIO_BASE + 0x15060)) // extra control
#define AUX_MU_LCR_REG    ((volatile unsigned int*) p2v(GPIO_BASE + 0x1504C)) // line control

#define AUX_MU_MCR_REG    ((volatile unsigned int*) p2v(GPIO_BASE + 0x15050)) // nodern control 
#define AUX_MU_BAUD       ((volatile unsigned int*) p2v(GPIO_BASE + 0x15068)) // baudrate

// AUX_MU_LSR_REG (p.15)
//     0x01 : RX FIFO 裡有資料可讀
//     0x20 : TX FIFO 可用，可發送新字元
#define AUX_MU_LSR_REG    ((volatile unsigned int*) p2v(GPIO_BASE + 0x15054)) 

// AUX_MU_IO_REG (p.11)
//     讀它 -> 獲取 UART 接收到的資料 (RX)
//     寫它 -> 發送 UART 傳輸的資料 (TX)
#define AUX_MU_IO_REG     ((volatile unsigned int*) p2v(GPIO_BASE + 0x15040))  

// 是否開啟 UART interrupt (當 AUX_MU_LCR_REG bit_7 = 0 的時候) (p.12)
// bit 0 : 開啟 RX interrupt
// bit 1 : 開啟 TX interrupt 
#define AUX_MU_IER_REG    ((volatile unsigned int*) p2v(GPIO_BASE + 0x15044)) 

// 看是哪種 uart interrupt 
// 0   : Interrupt Pending -> 0 = 有 IRQ 發生, 1 = 無 IRQ
// 1~2 : 00 : 沒 interrupt, 01 : TX, 10 : RX 
#define AUX_MU_IIR_REG    ((volatile unsigned int*) p2v(GPIO_BASE + 0x15048)) 

#define IRQ_PENDING1      ((volatile unsigned int*) p2v(MMIO_BASE + 0xB204)) // p.112
#define ENABLE_IRQS1      ((volatile unsigned int*) p2v(MMIO_BASE + 0xB210)) // p.112
#define DISABLE_IRQS1     ((volatile unsigned int*) p2v(MMIO_BASE + 0xB21c)) // p.112


#define IRQ_ENABLE1    ((volatile unsigned int*) p2v(0x3F00B210))


void uart_init();
void uart_send(unsigned int c);
char uart_recv(); 
void uart_send_str(char *s); 
void uart_recv_str(char* buf, unsigned int max_len);
void uart_send_hex(unsigned long value);
void uart_send_int(int num);
void uart_send_uint(unsigned int num);


#define BUFFER_MAX_SIZE 256u

#endif