#include "dtb.h"
#include "library.h"
#include "ramdisk.h"
#include "uart.h"
#include "mmu.h"

extern void* dtb_addr;
char* RAMDISK_BASE;
char* RAMDISK_END;

void fdt_traverse(fdt_callback callback){
    // uart_send_str("[Info] Device Tree traverse...\n");
    
    uart_send_str("[Info] DTB address   : ");
    uart_send_hex((unsigned long)dtb_addr);
    uart_send_str("\n");

    struct fdt_header* dtb_header_addr = (struct fdt_header*) dtb_addr;
    
    if(uint_be_to_le(&dtb_header_addr->magic) != FDT_MAGIC){
        uart_send_str("[Error] fdt_traverse : Invalid DTB header (magic wrong)\n");
        return ;
    }
    
    unsigned int structure_block_shift = uint_be_to_le(&(dtb_header_addr->off_dt_struct));
    char* structure_block_addr         = (char*) ((unsigned long) dtb_addr + (unsigned long) structure_block_shift);
    
    unsigned int structure_block_size  = uint_be_to_le(&(dtb_header_addr->size_dt_struct));
    char* structure_block_end_addr     = structure_block_addr + (unsigned long) structure_block_size;

    unsigned int string_block_shift    = uint_be_to_le(&(dtb_header_addr->off_dt_strings));
    char* string_block_addr            = (char*) ((unsigned long) dtb_addr + (unsigned long) string_block_shift);

    // uart_send_str("[Info] struct_ptr : ");
    // uart_send_hex((unsigned long)structure_block_addr);
    // uart_send_str("\n[Info] struct_size : ");
    // uart_send_int((unsigned long)structure_block_size);
    // uart_send_str("\n[Info] strings_ptr : ");
    // uart_send_hex((unsigned long)string_block_addr);
    // uart_send_str("\n");

    char* curr_addr = structure_block_addr;

    while(curr_addr < structure_block_end_addr){
        
        unsigned int token = uint_be_to_le((char*)curr_addr);
        curr_addr += 4;

        if(token == FDT_BEGIN_NODE){
            curr_addr += (strlen(curr_addr) + 1); // 跳過 unit name
            align(&curr_addr, 4);

        }else if(token == FDT_PROP){

            // 取 PROP 的 len, nameoff
            // nameoff 是該 property name 在 string block 的 offset
            unsigned int len = uint_be_to_le((char*)curr_addr); 
            curr_addr += 4;
            
            unsigned int nameoff = uint_be_to_le((char*)curr_addr);
            curr_addr += 4;
            
            char* prop_name = (char*)((unsigned long)string_block_addr + nameoff); 

            callback(prop_name, curr_addr, len);

            curr_addr += len;
            align(&curr_addr, 4);

        }else if(token == FDT_END_NODE) continue;
        else if(token == FDT_NOP) continue;
        else if (token == FDT_END) continue;
        else return ;
    }
}


void initramfs_callback(char *prop_name, void *prop_data, unsigned int prop_len) {
    if (strcmp(prop_name, "linux,initrd-start") == 0) {
        RAMDISK_BASE = (char*)(unsigned long) p2v(uint_be_to_le((char*)prop_data));
        // RAMDISK_BASE = (char*)(unsigned long)uint_be_to_le((char*)prop_data);
        uart_send_str("[Info] RAMDISK begin : ");
        uart_send_hex((unsigned long)RAMDISK_BASE);
        uart_send_str("\n");
    } 
    else if (strcmp(prop_name, "linux,initrd-end") == 0) {
        RAMDISK_END = (char*)(unsigned long) p2v(uint_be_to_le((char*)prop_data));
        // RAMDISK_END = (char*)(unsigned long)uint_be_to_le((char*)prop_data);
        uart_send_str("[Info] RAMDISK end   : ");
        uart_send_hex((unsigned long)RAMDISK_END);
        uart_send_str("\n");
    }
}



// #include "dtb.h"
// #include "library.h"
// #include "ramdisk.h"
// #include "uart.h"

// extern void* dtb_addr;
// char* RAMDISK_BASE;
// char* RAMDISK_END;


// void fdt_traverse(fdt_callback callback){
//     uart_send_str("[Info] Device Tree traverse...\n");
    
//     uart_send_str("[Info] DTB address : ");
//     uart_send_hex((unsigned long)dtb_addr);
//     uart_send_str("\n");

//     struct fdt_header* dtb_header_addr = (struct fdt_header*) dtb_addr;
    
//     if(uint_be_to_le(&dtb_header_addr->magic) != FDT_MAGIC){
//         uart_send_str("[Error] Invalid DTB header (magic wrong)\n");
//         return ;
//     }
    
//     unsigned int structure_block_shift = uint_be_to_le(&(dtb_header_addr->off_dt_struct));
//     char* structure_block_addr         = (char*) ((unsigned long) dtb_addr + (unsigned long) structure_block_shift);
    
//     unsigned int structure_block_size  = uint_be_to_le(&(dtb_header_addr->size_dt_struct));
//     char* structure_block_end_addr     = structure_block_addr + (unsigned long) structure_block_size;

//     unsigned int string_block_shift    = uint_be_to_le(&(dtb_header_addr->off_dt_strings));
//     char* string_block_addr            = (char*) ((unsigned long) dtb_addr + (unsigned long) string_block_shift);



//     uart_send_str("[Info] struct_ptr : ");
//     uart_send_hex((unsigned long)structure_block_addr);
//     uart_send_str("\n");
//     uart_send_str("[Info] struct_size : ");
//     uart_send_int((unsigned long)structure_block_size);
//     uart_send_str("\n");
//     uart_send_str("[Info] strings_ptr : ");
//     uart_send_hex((unsigned long)string_block_addr);
//     uart_send_str("\n");



//     char* curr_addr = structure_block_addr;

//     while(curr_addr < structure_block_end_addr){
        
//         unsigned int token = uint_be_to_le((char*)curr_addr);
//         curr_addr += 4;

//         if(token == FDT_BEGIN_NODE){
//             curr_addr += (strlen(curr_addr) + 1); // 跳過 unit name
//             align(&curr_addr, 4);

//         }else if(token == FDT_PROP){

//             // 取 PROP 的 len, nameoff
//             // nameoff 是該 property name 在 string block 的 offset
//             unsigned int len = uint_be_to_le((char*)curr_addr); 
//             curr_addr += 4;
            
//             unsigned int nameoff = uint_be_to_le((char*)curr_addr);
//             curr_addr += 4;
            
//             char* prop_name = (char*)((unsigned long)string_block_addr + nameoff); 

//             callback(prop_name, curr_addr, len);

//             curr_addr += len;
//             align(&curr_addr, 4);

//         }else if(token == FDT_END_NODE) continue;
//         else if(token == FDT_NOP) continue;
//         else if (token == FDT_END) continue;
//         else return ;
//     }
// }


// // void initramfs_callback(char *prop_name, void *prop_data, unsigned int prop_len) {
// //     if (strcmp(prop_name, "linux,initrd-start") == 0) {
// //         RAMDISK_BASE = (char*)(unsigned long)uint_be_to_le((char*)prop_data);
// //         uart_send_str("[Info] initramfs address: ");
// //         uart_send_hex((unsigned int)(unsigned long)RAMDISK_BASE);
// //         uart_send_str("\n");
// //     }
// // }



// void initramfs_callback(char *prop_name, void *prop_data, unsigned int prop_len) {
//     if (strcmp(prop_name, "linux,initrd-start") == 0) {
//         RAMDISK_BASE = (char*)(unsigned long)uint_be_to_le((char*)prop_data);
//         uart_send_str("[Info] ramdisk begin address: ");
//         uart_send_hex((unsigned int)(unsigned long)RAMDISK_BASE);
//         uart_send_str("\n");
//     } 
//     else if (strcmp(prop_name, "linux,initrd-end") == 0) {
//         RAMDISK_END = (char*)(unsigned long)uint_be_to_le((char*)prop_data);
//         uart_send_str("[Info] ramdisk end address: ");
//         uart_send_hex((unsigned int)(unsigned long)RAMDISK_END);
//         uart_send_str("\n");
//     }
// }