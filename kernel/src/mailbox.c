#include "mailbox.h"
#include "library.h"
#include "uart.h"

unsigned int mailbox_call(unsigned char channel, volatile unsigned int* mailbox){
    
    unsigned int mailbox_addr = (unsigned int)(unsigned long)mailbox;
    
    while(*MAILBOX_STATUS & MAILBOX_FULL){ // Mailbox 有硬體的 FIFO, 若 full 就不能再裝ㄌ
        __asm__ volatile("nop");
    }
    
    *MAILBOX_WRITE = (mailbox_addr & ~0xF) | (channel & 0xF);
    
    unsigned int data;

    while(1){
        while(*MAILBOX_STATUS & MAILBOX_EMPTY)__asm__ volatile("nop");
        data = *MAILBOX_READ;       // 這裡一定要多一個變數 data 來存，直接用 *MAILBOX_READ 的話 mailbox[5] 會是原本的 0x00000000
        if((data & 0xF) == channel){ // 確定 channel 是對的
            return (data & ~0xF) == mailbox_addr; // 確定 buffer address 是對的
        }
    }
    return 0;
}


// unsigned int mailbox_call(unsigned char channel, unsigned int *_mailbox) {
//     unsigned int readChannel = (((unsigned int)((unsigned long)_mailbox) & ~0xF) | (channel & 0xF));
//     while (*MAILBOX_STATUS & MAILBOX_FULL)
//     {
//     }
//     *MAILBOX_WRITE = readChannel;
//     while (1)
//     {
//         while (*MAILBOX_STATUS & MAILBOX_EMPTY)
//         {
//         }
//         if (readChannel == *MAILBOX_READ)
//         {
//             return _mailbox[1] == 0x80000000;
//         }
//     }
//     return 0;
// }



unsigned int get_revision(){
    
    // uart_send_str("try to get board revision...\r\n");
    
    volatile unsigned int __attribute__((aligned(16))) mailbox[7];

    
    mailbox[0] = 7 * 4;                 // [0] = buffer size : 整個 buffer 長度（bytes）, 例如要放 7 個 unsigned int，就是 7 * 4 = 28 bytes
    
    mailbox[1] = REQUEST_CODE;          // [1] = 本次呼叫整體的 Request/Response Code : ARM 寫進去時通常先放 0x00000000 (TAG_REQUEST)，代表要 GPU 執行, 
                                        //                                            GPU 回傳後，如果成功執行會把這格設為 0x80000000 (REQUEST_SUCCEED)，失敗會是 0x80000001 (REQUEST_FAILED)
    
    mailbox[2] = TAGS_BOARD_REVISION;   // [2] = Tag Identifier : 每個「Property」都有自己的 ID, 0x00010002 是「Board Revision」
    
    mailbox[3] = 4;                     // [3] = Value buffer size (bytes) : 這次要往後讀幾個 bytes 來裝 GPU 回傳的數值。例如 Board Revision 用 4 bytes
    
    mailbox[4] = TAG_REQUEST_CODE;      // [4] = 該 Tag 自己的 Tag Request/Response Code : ARM 寫時通常放 0 (TAG_REQUEST)。GPU 寫回時也可能填入實際執行結果
    
    mailbox[5] = 0;                     // [5] = Value Buffer : 這裡先填 0，等 GPU 執行完會把具體數值寫進來

    mailbox[6] = END_TAG;               // [6] = end tag
    
    int success = mailbox_call(8, (volatile unsigned int*)&mailbox);
    if(!success){
        uart_send_str("[warning] : get revision failed!\n");
        return 0;
    }
    else{
        char revision_str[20];  
        int2_hex_str(mailbox[5], sizeof(unsigned int), revision_str);
        uart_send_str("Board Revision: ");
        uart_send_str(revision_str);
        return (mailbox[1] == REQUEST_SUCCEED);
    }
}



unsigned int get_memory_info(void){
    //uart_send_str("try to get ARM memory info...\r\n");
    volatile unsigned int __attribute__((aligned(16))) mailbox[8];
    
    mailbox[0] = 8 * 4;                 
    
    mailbox[1] = REQUEST_CODE;
                              
    mailbox[2] = TAGS_ARM_MEMORY;       
    
    mailbox[3] = 8;                     
    
    mailbox[4] = TAG_REQUEST_CODE;      
    
    mailbox[5] = 0;                     

    mailbox[7] = END_TAG;               
    
    int success = mailbox_call(8, (volatile unsigned int*)&mailbox);
    if(!success){
        uart_send_str("[warning] : get ARM memory info failed\n");
        return 0;
    }
    else{
        char base_str[20];  
        int2_hex_str(mailbox[5], sizeof(unsigned int), base_str);
        uart_send_str("ARM Memory Base Address : ");
        uart_send_str(base_str);
        uart_send_str(" (btyes)\n");

        char size_str[20];  
        int2_hex_str(mailbox[6], sizeof(unsigned int), size_str);
        uart_send_str("ARM Memory Size : ");
        uart_send_str(size_str);
        uart_send_str(" (btyes)");
        return (mailbox[1] == REQUEST_SUCCEED);
    }
}