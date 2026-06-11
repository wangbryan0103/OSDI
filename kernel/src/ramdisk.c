#include "ramdisk.h"
#include "library.h"
#include "uart.h"
#include "timer.h"
#include "thread.h"

#define USER_PROGRAM_LOAD_ADDR 0x200000
#define USER_STACK_SIZE 0x2000

#define HEADER_SIZE 110
// unsigned long HEADER_SIZE = sizeof(struct cpio_header);




struct cpio_file get_file(char* target_file){
    char* curr_ramdisk_ptr = (char*) RAMDISK_BASE;
    struct cpio_file file = {};
    file.size = -1;
    while(1){
        struct cpio_header* header =  (struct cpio_header*) curr_ramdisk_ptr;
        if(memcmp(header->c_magic, CPIO_MAGIC, 6)) {
            uart_send_str("[Error] get_file : format is not match\n");
            break;
        }
        unsigned long curr_namesize = hexstr_to_ulong(header->c_namesize, (unsigned int)sizeof(header->c_namesize));
        unsigned long curr_filesize = hexstr_to_ulong(header->c_filesize, (unsigned int)sizeof(header->c_namesize));

        char* curr_filename = curr_ramdisk_ptr + HEADER_SIZE; 

        if((!strcmp(curr_filename, "TRAILER!!!"))) break;
        
        if(!strcmp(curr_filename, target_file)){

            char* curr_file_data = curr_filename + curr_namesize;
            align(&curr_file_data, 4);

            file.name = curr_filename;
            file.size = curr_filesize;
            file.data = curr_file_data;
            return file;
        }

        unsigned long shitf1 = HEADER_SIZE + curr_namesize;
        align((char**)&shitf1, 4);
        unsigned long shitf2 = curr_filesize;
        align((char**)&shitf2, 4);
        curr_ramdisk_ptr += (shitf1 + shitf2);
    }
    return file;
}







void ramdisk_cat(char* target_file){
    struct cpio_file file = get_file(target_file);
    if (file.size == 0) {
        uart_send_str("[Error] ramdisk_cat : No such file.\n");
        return;
    }
    for(int i = 0; i < file.size; ++i){
        uart_send(file.data[i]);
    }
}


void push_user_program(char* program_name) {
    struct cpio_file prog = get_file(program_name);
    if (prog.size == 0) {
        uart_send_str("[Error] run_user_program : No such user program.\n");
        return;
    }

    create_thread(prog.data, nullptr);
    return;
}





void run_user_program(char* program_name){
    struct cpio_file file = get_file(program_name);

    if (file.size == 0) {
        uart_send_str("[Error] run_user_program : No such user program.\n");
        return;
    }
    
    char* load_addr = (char*) USER_PROGRAM_LOAD_ADDR;
    for (int i = 0; i < file.size; ++i) {
        load_addr[i] = file.data[i];
    }
    
    enable_timer_interrupt();
    asm volatile(
        "mrs x0, cntfrq_el0\n"    // 一秒的 tick 數
        "lsl x0, x0, #1\n"        // 兩秒的 tick 數
        "msr cntp_tval_el0, x0\n" // 設定相對時間 = 2 sec
    );
    asm volatile("msr sp_el0, %0" :: "r"(USER_PROGRAM_LOAD_ADDR + USER_STACK_SIZE));  // 設定 EL0 的 SP
    asm volatile("msr elr_el1, %0" :: "r"(USER_PROGRAM_LOAD_ADDR)); // 設定程式跳轉點
    asm volatile("mov x0, #0x000\n\t"    // 設定 PSTATE(SPSR_EL1)
                 "msr spsr_el1, x0\n\t"  // PSTATE = EL0t, interrupt masked (EL0沒有h)
                 "eret");
}



void ramdisk_ls(){
    // uart_send_str("[Debug] first few bytes in RAMDISK:\n");
    // for (int i = 0; i < 16; i++) {
    //     uart_send_hex(*(unsigned char*)(RAMDISK_BASE + i));
    //     uart_send_str(" ");
    // }
    // uart_send_str("\n");

    char* curr_ramdisk_ptr = (char*) RAMDISK_BASE;
    // uart_send_str("[Debug] curr_ramdisk_ptr : ");
    // uart_send_hex((unsigned long)curr_ramdisk_ptr);
    // uart_send_str("\n");
    while(curr_ramdisk_ptr < RAMDISK_END){
        struct cpio_header* header =  (struct cpio_header*) curr_ramdisk_ptr;

        // uart_send_str("[Debug] CPIO_MAGIC = ");
        // char str[7];
        // for (int i = 0; i < 6; i++) {
        //     str[i] = header->c_magic[i];
        // }
        // str[6] = '\0';
        // uart_send_str(str);
        // uart_send_str("\n");
        
        if(memcmp(header->c_magic, CPIO_MAGIC, 6) != 0) {
            uart_send_str("[Error] ramdisk_ls : invalid cpio header (magic wrong)\n");
            return ;
        }

        unsigned long curr_namesize = hexstr_to_ulong(header->c_namesize, (unsigned int)sizeof(header->c_namesize));
        unsigned long curr_filesize = hexstr_to_ulong(header->c_filesize, (unsigned int)sizeof(header->c_filesize));


        char* curr_filename = curr_ramdisk_ptr + HEADER_SIZE; // 跳過 header 後面緊接著就是 filename 本身

        if ( (!strcmp(curr_filename, "TRAILER!!!")) || (!strcmp(curr_filename, "./TRAILER!!!")) ) break;

        uart_send_str(curr_filename);
        uart_send_str("\n");

        
        char* file_data = curr_filename + curr_namesize;
        align(&file_data, 4);
        char* next_header = file_data + curr_filesize;
        align(&next_header, 4);
        curr_ramdisk_ptr = next_header;        

        // unsigned long shitf1 = HEADER_SIZE + curr_namesize;
        // align(&shitf1, 4);
        // unsigned long shitf2 = curr_filesize;
        // align(&shitf2, 4);
        // curr_ramdisk_ptr += (shitf1 + shitf2);
    }
}