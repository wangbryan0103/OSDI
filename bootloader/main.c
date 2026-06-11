#include "uart.h"

#define KERNEL_LOAD_ADDR 0x80000
#define BOOT_MAGIC 0x544F4F42  // "BOOT" 

void recv_kernel(){
    char *kernel_addr = (char *)KERNEL_LOAD_ADDR;

    unsigned int kernel_size = 0,
                 conputed_checksum = 0,
                 received_checksum = 0;

    unsigned char magic_buffer[4],
                  kernel_size_buffer[4],
                  checksum_buffer[4];
    
    uart_send_str("[Info] Bootloader Init SUCCESS\r\n");

    // uint64_t dtb_addr = get_dtb_addr();
    
    while (uart_recv() != '!'){}
    uart_send_str("[Info] Transfer Header...\r\n");
    
    
    for (int i = 0; i < 4; i++) magic_buffer[i] = uart_recv(); // 接收 BOOT magic 
    if (*(unsigned int*)magic_buffer != BOOT_MAGIC){
        uart_send_str("[Error] Invalid Pseudo Header (magic)\r\n");
        return;
    }
    uart_send_str("[Info] Pseudo Header Correct\r\n");
    

    for (int i = 0; i < 4; i++){                             // 接收 kernel size
        kernel_size_buffer[i] = uart_recv();
        kernel_size |= (kernel_size_buffer[i] << (8 * i));
    }
    uart_send_str("[Info] Kernel Size Received\r\n");
    

    for (int i = 0; i < 4; i++){                             // 接收 checksum
        checksum_buffer[i] = uart_recv();
        received_checksum |= (checksum_buffer[i] << (8 * i));
    }
    uart_send_str("[Info] Checksum Received\r\n");
    

    uart_send_str("[Info] Kernel Transfer...\r\n");       // 接收 kernel
    for (unsigned int i = 0; i < kernel_size; i++){
        unsigned char c = uart_recv();
        *kernel_addr++ = c;
        conputed_checksum ^= c;
    }

    if (conputed_checksum != received_checksum){                    // 比較 "傳的checksum" 和 "用kernel算出來的checksum"
        uart_send_str("[Error] Checksum Mismatch!\r\n");
        return;
    }
    
    uart_send_str("[Info] Checksum correct\r\n");


    uart_send_str("[Info] Kernel Transfer Done\r\n");
    uart_send_str("[Info] Jump to Kernel...\r\n");
    __asm__ volatile("nop");
    void (*kernel_boot_addr)() = (void (*)())KERNEL_LOAD_ADDR; // 跳到 kernel 的 boot.S
    kernel_boot_addr();
}



void main(){
    uart_init();
    uart_send_str("[Info] Bootloader start\n");
    uart_send_str("[Info] Wait kernel transfer...\n");
    recv_kernel();
    while (1);
}
