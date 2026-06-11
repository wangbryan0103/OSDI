#include "shell.h"
#include "library.h"
#include "uart.h"
#include "mailbox.h"
#include "reboot.h"
#include "allocate.h"

#include "ramdisk.h"
#include "exception.h"
#include "timer.h"
#include "thread.h"
#include "system_call.h"
#include "process.h"

void command_not_found(char* cmd){
    uart_send_str("command not found : ");
    uart_send_str(cmd);
}

void command_overflow(char * cmd){
    uart_send_str("command too long : ");
    uart_send_str(cmd);
}

void command_hello(){
    uart_send_str("hello world!");
}

void command_unicorn(){
    uart_send_str("        _/|\n");
    uart_send_str("    __/  •_)\n");
    uart_send_str(" ∫(      |\n");
    uart_send_str("   U----U");
}

void command_revision(){
    get_revision();
}

void command_memory(){
    get_memory_info();
}

void command_mailbox(){
    uart_send_str("Mailbox info :\n");
    get_revision();
    uart_send_str("\n");
    get_memory_info();
}

void command_reboot(){
    reboot();
}



char* command_parse(char** cmd_ptr){
    char* c_ptr = *cmd_ptr;
    while(*c_ptr == ' ' || *c_ptr == '\t') ++c_ptr;
    if(*c_ptr == '\0') return 0;
    char* word_ptr = c_ptr;
    while(*c_ptr != ' ' && *c_ptr != '\0') ++c_ptr;
    if(*c_ptr != '\0'){
        *c_ptr = '\0';
        ++c_ptr;
    }
    *cmd_ptr = c_ptr;
    return word_ptr;
}

void command_help(){
    uart_send_str("================ Commands List ================\n");
    uart_send_str("help       : print this help menu\n");
    uart_send_str("hello      : print hello world\n");
    uart_send_str("unicorn    : print a cute unicorn\n");
    uart_send_str("revision   : print ARM board revision\n");
    uart_send_str("memory     : print ARM memory base address and size\n");
    uart_send_str("mailbox    : print hardware's information\n");
    uart_send_str("reboot     : reboot the kernel\n");
    uart_send_str("malloc     : allocate memory of given size\n");
    uart_send_str("        p1 : memory size (bytes)\n");
    uart_send_str("ls         : list all file in ramdisk\n");
    uart_send_str("cat        : print file content\n");
    uart_send_str("        p1 : file name\n");
    uart_send_str("rup        : run user program\n");
    uart_send_str("        p1 : program name\n");
    uart_send_str("top        : set timer for callback function : send_message\n");
    uart_send_str("        p1 : message\n");
    uart_send_str("        p2 : time\n");
    uart_send_str("alc        : alloc request space & return the begin address\n");
    uart_send_str("        p1 : requesy bytes\n");
    uart_send_str("free       : free a memory space which is allocated by command \"alc\" \n");
    uart_send_str("save       : reserve memory a range of memory space\n");
    uart_send_str("        p1 : begin address\n");
    uart_send_str("        p2 : end address\n");
    uart_send_str("fhi        : print frame information\n");
    uart_send_str("chi        : print chunk information\n");
    uart_send_str("=============================================\n");
}


void async_shell() {
    uart_send_str("\n");
    char* curr_cmd_addr = read_buffer;
    char* command_name  = command_parse(&curr_cmd_addr);
    if      (!strcmp(command_name, "help")) command_help();
    else if (!strcmp(command_name, "hello")) command_hello();
    else if (!strcmp(command_name, "unicorn")) command_unicorn();
    else if (!strcmp(command_name, "revision")) command_revision();
    else if (!strcmp(command_name, "memory")) command_memory();
    else if (!strcmp(command_name, "mailbox")) command_mailbox();
    else if (!strcmp(command_name, "reboot")) command_reboot();
    else if (!strcmp(command_name, "malloc")){
        
        char* para1 = command_parse(&curr_cmd_addr);
        if(para1 == 0){
            uart_send_str("[Error] : no allocate size\n");
        }

        unsigned int alloc_size = stoi(para1, strlen(para1));
        if(alloc_size == 0){
            uart_send_str("[Error] : allocate size can NOT be zero\n");
        }

        char* alloc_space  = alloc_byte(alloc_size);
        if(alloc_space == nullptr) uart_send_str("[Error] : memory allocate FAIL\n");
        else{
            uart_send_str("Memory allocate SUCCESS\n");
            uart_send_str("address : ");
            uart_send_hex((unsigned long)alloc_space);
            uart_send_str("\nsize : ");
            uart_send_str(para1);
            uart_send_str("\n");
        }
    }
    else if (!strcmp(command_name, "ls")) ramdisk_ls();
    else if (!strcmp(command_name, "cat")){
        char* para1 = command_parse(&curr_cmd_addr);
        // uart_send_str(para1);
        ramdisk_cat(para1);
    }
    else if (!strcmp(command_name, "rup")){ // run user program
        char* para1 = command_parse(&curr_cmd_addr);
        run_user_program(para1);
    }
    else if (strcmp(command_name, "top") == 0){ // time out print
        char* para1 = command_parse(&curr_cmd_addr);
        char* para2 = command_parse(&curr_cmd_addr);
        setTimeout(para1, stoi(para2, strlen(para2)));
    }
    else if (!strcmp(command_name, "alc")){ 
        char* para1 = command_parse(&curr_cmd_addr);
        unsigned int alloc_size = (unsigned int) stoi(para1, strlen(para1));
        char* alloc_ptr = alloc_byte(alloc_size);
        
        if(alloc_ptr == nullptr)
            uart_send_str("[Error] : buddy system allocate FAIL\n");
        else{
            uart_send_str("[Info] allocate success\n");
            uart_send_str("       address : ");
            uart_send_hex((unsigned long)alloc_ptr);
            uart_send_str("\n");
            uart_send_str("       size    : ");
            uart_send_str(para1);
            uart_send_str(" (bytes)\n");
        }
    }
    else if (!strcmp(command_name, "free")){ 
        char* para1 = command_parse(&curr_cmd_addr);
        unsigned long free_ptr;
        if(para1[0] == '0' && para1[1] == 'x') free_ptr = stoi(para1, strlen(para1));
        free((void*)free_ptr);
    }
    else if (!strcmp(command_name, "save")){
        char* para1 = command_parse(&curr_cmd_addr);
        char* para2 = command_parse(&curr_cmd_addr);
        unsigned long begin_ptr, end_ptr;
        if(para1[0] == '0' && para1[1] == 'x') begin_ptr = stoi(para1, strlen(para1));
        if(para2[0] == '0' && para2[1] == 'x') end_ptr = stoi(para2, strlen(para2));
        memory_reserve(begin_ptr, end_ptr);
    }
    else if (!strcmp(command_name, "fhi")) frameHead_info();
    else if (!strcmp(command_name, "chi")) chunkHead_info();
    else command_not_found(command_name);
    read_begin = 0;
    read_end = 0;
    write_begin = 0;
    write_end = 0;
    for (int i = 0; i < BUFFER_MAX_SIZE; i++) read_buffer[i] = 0;
    uart_send_str("\n# ");
}


// ====================================================================================================
//                                                  SAVE
// ====================================================================================================


void shell(){
    uart_send_str("[Info] Shell Init Success\r\n");
    
    char command_buffer[MAX_BUFFER_LEN];
    while(1){ 
        strset(command_buffer, 0, MAX_BUFFER_LEN);
        uart_send_str("\n# ");
        uart_recv_str(command_buffer, MAX_BUFFER_LEN);
        // ========== 換掉這裡 ==========


        char* curr_cmd_addr = command_buffer;
        char* command_name  = command_parse(&curr_cmd_addr);
        if      (!strcmp(command_name, "help")) command_help();
        else if (!strcmp(command_name, "hello")) command_hello();
        else if (!strcmp(command_name, "unicorn")) command_unicorn();
        else if (!strcmp(command_name, "revision")) command_revision();
        else if (!strcmp(command_name, "memory")) command_memory();
        else if (!strcmp(command_name, "mailbox")) command_mailbox();
        else if (!strcmp(command_name, "reboot")) command_reboot();
        else if (!strcmp(command_name, "malloc")){
            
            char* para1 = command_parse(&curr_cmd_addr);
            if(para1 == 0){
                uart_send_str("[Error] : no allocate size\n");
                continue;
            }

            unsigned int alloc_size = stoi(para1, strlen(para1));
            if(alloc_size == 0){
                uart_send_str("[Error] : allocate size can NOT be zero\n");
                continue;
            }

            char* alloc_space  = alloc_byte(alloc_size);
            if(alloc_space == nullptr) uart_send_str("[Error] : memory allocate FAIL\n");
            else{
                uart_send_str("Memory allocate SUCCESS\n");
                uart_send_str("address : ");
                uart_send_hex((unsigned long)alloc_space);
                uart_send_str("\nsize : ");
                // uart_send_uint(alloc_size);
                uart_send_str(para1);
                uart_send_str("\n");
            }
        }
        else if (!strcmp(command_name, "ls")) ramdisk_ls();
        else if (!strcmp(command_name, "cat")){
            char* para1 = command_parse(&curr_cmd_addr);
            ramdisk_cat(para1);
        }
        else if (!strcmp(command_name, "rup")){
            char* para1 = command_parse(&curr_cmd_addr);
            run_user_program(para1);
        }
        else if (strcmp(command_name, "top") == 0){ // time out print
            char* para1 = command_parse(&curr_cmd_addr);
            char* para2 = command_parse(&curr_cmd_addr);
            setTimeout(para1, stoi(para2, strlen(para2)));
        }
        else if (!strcmp(command_name, "alc")){ 
            char* para1 = command_parse(&curr_cmd_addr);
            unsigned int alloc_size = (unsigned int) stoi(para1, strlen(para1));
            char* alloc_ptr = alloc_byte(alloc_size);
            
            if(alloc_ptr == nullptr)
                uart_send_str("[Error] : buddy system allocate FAIL\n");
            else{
                uart_send_str("[Info] allocate success\n");
                uart_send_str("       address : ");
                uart_send_hex((unsigned long)alloc_ptr);
                uart_send_str("\n");
                uart_send_str("       size    : ");
                uart_send_str(para1);
                uart_send_str(" (bytes)\n");
            }
        }
        else if (!strcmp(command_name, "free")){ 
            char* para1 = command_parse(&curr_cmd_addr);
            unsigned long free_ptr;
            if(para1[0] == '0' && para1[1] == 'x') free_ptr = stoi(para1, strlen(para1));
            free((void*)free_ptr);
        }
        else if (!strcmp(command_name, "save")){
            char* para1 = command_parse(&curr_cmd_addr);
            char* para2 = command_parse(&curr_cmd_addr);
            unsigned long begin_ptr, end_ptr;
            if(para1[0] == '0' && para1[1] == 'x') begin_ptr = stoi(para1, strlen(para1));
            if(para2[0] == '0' && para2[1] == 'x') end_ptr = stoi(para2, strlen(para2));
            memory_reserve(begin_ptr, end_ptr);
        }
        else if (!strcmp(command_name, "fhi")) frameHead_info();
        else if (!strcmp(command_name, "chi")) chunkHead_info();

        else command_not_found(command_name);
    }
}


// ====================================================================================================
//                                                  SAVE
// ====================================================================================================
