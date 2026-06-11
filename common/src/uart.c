#include "uart.h"
#include "../../kernel/include/exception.h"

#define GPFSEL1_GPIO14_SHIFT 12   // 10~19, each : 3 bits
#define GPFSEL1_GPIO15_SHIFT 15   // 10~19, each : 3 bits
#define GPPUDCLK0_GPOI14_SHIFT 14 // 0~31, each : 1 bit
#define GPPUDCLK0_GPOI15_SHIFT 15 // 0~31, each : 1 bit
#define GPIO_MASK 0b111  // 3-bit mask 
#define GPIO_ALT5 0b010 






void uart_init(){

    // GPFSEL1 的 FSEL14 和 FSEL15 分別對應 12-14, 15-17 bits (p.92)
    //      010 = GPIO Pin 9 takes alternate function 5
    unsigned int reg_val = *GPFSEL1;
    reg_val &= ~((GPIO_MASK << GPFSEL1_GPIO14_SHIFT) | (GPIO_MASK << GPFSEL1_GPIO15_SHIFT)); // 0b XXXXXXXXXXXXXXX 000,000 XXXXXXXXXXXX
    reg_val |=  ((GPIO_ALT5 << GPFSEL1_GPIO14_SHIFT) | (GPIO_ALT5 << GPFSEL1_GPIO15_SHIFT)); // 0b XXXXXXXXXXXXXXX 010,010 XXXXXXXXXXXX  
    *GPFSEL1 = reg_val; 
    
    // GPPUD : 0~1 bits -> 00 = Off – disable pull-up/down
    *GPPUD = 0b00; 
    unsigned int wait_cycle = 150;
    while(wait_cycle--) __asm__ volatile("nop");
    
    // GPPUDCLK0 : 0~31 bits
    //     0 = No Effect
    //     1 = Assert Clock on line (n)
    *GPPUDCLK0 = (0b1 << GPPUDCLK0_GPOI14_SHIFT) | (0b1 << GPPUDCLK0_GPOI15_SHIFT);
    wait_cycle = 150;
    while(wait_cycle--) __asm__ volatile("nop");
    
    *GPPUD = 0b00;
    *GPPUDCLK0 = 0b00;

    *AUX_ENABLE |= 1;     // mini UART register can be accessed
    *AUX_MU_CNTL_REG = 0; // disable transmitter & receiver during configuration (p.17)
    *AUX_MU_IER_REG  = 0;   // disable interrupt 
    *AUX_MU_LCR_REG  = 3;   // data size = 8 bit
    *AUX_MU_MCR_REG  = 0;   // diable auto flow control
    *AUX_MU_BAUD     = 270;
    *AUX_MU_IIR_REG  = 6; 
    *AUX_MU_CNTL_REG = 0b11; // enable transmitter & receiver during configuration (p.17)
}


char uart_recv(){
    char c;
    while (!(*AUX_MU_LSR_REG & 0x01)) __asm__ volatile("nop");
    c = *AUX_MU_IO_REG;
    return c;
}

void uart_send(unsigned int c){
    while (!(*AUX_MU_LSR_REG & 0x20)) __asm__ volatile("nop");
    *AUX_MU_IO_REG = c;
}

void uart_send_str(char *s){
    while (*s) {
        if (*s == '\n') uart_send('\r'); 
        uart_send(*s++);
    }
}

void uart_send_hex(unsigned long value){
  char hex_digits[] = "0123456789ABCDEF";
  uart_send_str("0x");
  for (int i = 60; i >= 0; i -= 4) uart_send(hex_digits[(value >> i) & 0xF]);
}


void uart_send_int(int num){
    char buffer[20]; 
    int i = 0;
    int negative = 0;

    if(num == 0){ 
        uart_send_str("0");
        return;
    }

    if(num < 0){ 
        negative = 1;
        num *= (-1);
    }

    while(num > 0){ 
      buffer[i++] = '0' + (num % 10);
      num /= 10;
    }   
    if(negative) buffer[i++] = '-'; 
    buffer[i] = '\0';

    for(int j = 0; j < i / 2; j++){
        char temp = buffer[j];
        buffer[j] = buffer[i - j - 1];
        buffer[i - j - 1] = temp;
    }
    uart_send_str(buffer); 
}


void uart_send_uint(unsigned int num){
    char buffer[20]; 
    int i = 0;

    if(num == 0){ 
        uart_send_str("0");
        return;
    }

    while(num > 0){ 
      buffer[i++] = '0' + (num % 10);
      num /= 10;
    }   
    buffer[i] = '\0';

    for(int j = 0; j < i / 2; j++){
        char temp = buffer[j];
        buffer[j] = buffer[i - j - 1];
        buffer[i - j - 1] = temp;
    }
    uart_send_str(buffer); 
}



char uart_recv_command(){
    // uart_send_str("[Info] ========== uart_recv_command() ==========\n");
    char c = uart_recv();
    if (c == 0x08 || c == 0x7F) return '\b';
    else if(c == '\r' || c == '\n'){
        uart_send('\r');  
        uart_send('\n');  
        return '\n';  
    }
    else uart_send(c);
    return c;
}


void uart_recv_str(char* buf, unsigned int max_len){
    // uart_send_str("[Info] ========== uart_recv_str() ==========\n");
    unsigned int index = 0;
    while(1){
        char c = uart_recv_command();  
        
        if (c == '\r' || c == '\n'){  
            buf[index] = '\0';  
            break;  
        }else if(c == '\b'){
            if (index > 0){
                uart_send('\b');  
                uart_send(' ');   
                uart_send('\b'); 
                buf[--index] = '\0';  
            }
        }else if(index < max_len - 1){
            buf[index++] = c;  
        }
    }
}

