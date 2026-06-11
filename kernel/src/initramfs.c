#include "allocate.h"
#include "initramfs.h"
#include "ramdisk.h"
#include "uart.h"
#include "library.h"
#include "vfs.h"


int ramfs_write(file_t* file, void* buf, unsigned int len) { uart_send_str("[Debug] ramfs_write\n");
    return -1; //  read-only, 不能 wrtie
}

int ramfs_read(file_t* file, void* buf, unsigned int len) { uart_send_str("[Debug] ramfs_read\n");
    vnode_t* node = file->vnode;
    initramfs_internal_t* internal = (initramfs_internal_t*)node->internal;
    
    unsigned int read_end = (file->f_pos + len > internal->size) ? (internal->size - file->f_pos) : len;      
    memcpy(buf, (char*)internal->content + file->f_pos, read_end);
    file->f_pos += read_end;
    return (int)read_end;
}

int ramfs_open(vnode_t* file_node, file_t** target) { uart_send_str("[Debug] ramfs_open\n");
    return 0; 
}

int ramfs_close(file_t* file) { uart_send_str("[Debug] ramfs_close\n");
    free(file);
    return 0;
}

long ramfs_lseek64(file_t* file, long offset, int whence) { uart_send_str("[Debug] ramfs_lseek64\n");
    return 0; 
}

int ramfs_lookup(vnode_t* dir_node, vnode_t** target, char* component_name) { uart_send_str("[Debug] ramfs_lookup\n");
    initramfs_internal_t* internal = (initramfs_internal_t*)dir_node->internal;
    for (int i = 0; i < DIR_ENTRIES; ++i) {
        if (!strcmp(internal->dir_entries[i].name, component_name)) {
            *target = internal->dir_entries[i].vnode;
            return 0; 
        }
    }
    return -1;
}

int ramfs_create(vnode_t* dir_node, vnode_t** target, char* component_name) { uart_send_str("[Debug] ramfs_create\n");
    return -1; // read-only, 不能 create
}

int ramfs_mkdir(vnode_t* dir_node, vnode_t** target, char* component_name) { uart_send_str("[Debug] ramfs_mkdir\n");
    return -1; // read-only, 不能 create
}

file_operations_t initramfs_fops = {
    .write = ramfs_write,
    .read = ramfs_read,
    .open = ramfs_open,
    .close = ramfs_close,
    .lseek64 = ramfs_lseek64,
};

vnode_operations_t initramfs_vops = {
    .lookup = ramfs_lookup,
    .create = ramfs_create,
    .mkdir = ramfs_mkdir,
};

// 之後不能 create, 一定要分開寫
int ramfs_init_create(vnode_t *dir_node, vnode_t **target_vnode, char *component_name) { uart_send_str("[Debug] ramfs_init_create\n");
    
    if (ramfs_lookup(dir_node, target_vnode, component_name) == 0) { uart_send_str("[Error] File already exists\n"); return -1;  }

    uart_send_str("[Info] Create file \""); uart_send_str((char *)component_name); uart_send_str("\" under \""); uart_send_str(((initramfs_internal_t*)dir_node->internal)->name); uart_send_str("\"\n");

    vnode_t* new_vnode = (vnode_t*)alloc_byte(sizeof(vnode_t));
    new_vnode->mount = dir_node->mount;
    new_vnode->v_ops = &initramfs_vops;
    new_vnode->f_ops = &initramfs_fops;      
    new_vnode->parent = dir_node; 
    new_vnode->internal = alloc_byte(sizeof(initramfs_internal_t));

    initramfs_internal_t* internal = (initramfs_internal_t*)new_vnode->internal;
    internal->size = 0;
    internal->content = nullptr;
    strcpy(internal->name, component_name);

    initramfs_internal_t* dir_inter = (initramfs_internal_t*)dir_node->internal;
    int i;
    for (i = 0; i < DIR_ENTRIES; ++i) { 
        
        if (dir_inter->dir_entries[i].vnode == nullptr) {
            dir_inter->dir_entries[i].vnode = new_vnode;
            strcpy(dir_inter->dir_entries[i].name, component_name);
            dir_inter->child_count++;
            break;
        }
    }
    if (i == DIR_ENTRIES) {
        uart_send_str("[Error] Directory entry full\n");
        free(new_vnode->internal);
        free(new_vnode);
        return -1; // 目錄滿了
    }
    *target_vnode = new_vnode;
    return 0; 
}

static void ramfs_parse_init() {

    vnode_t *root_vnode = nullptr; // 先找 file sysytem 根 vnode
    if (vfs_lookup("/initramfs", &root_vnode) != 0) { uart_send_str("[Error] Root directory not found\n"); return; }

    char *cur_addr = RAMDISK_BASE; // 從頭 parse
    struct cpio_header *header = (struct cpio_header *)RAMDISK_BASE;
    
    while (strcmp((char *) (cur_addr + sizeof(struct cpio_header)), "TRAILER!!!")) {
        
        int filesize = hexstr_to_ulong(header->c_filesize, 8);
        int namesize = hexstr_to_ulong(header->c_namesize, 8);

        for (int i = 0; i < 6; ++i) 
            if (header->c_magic[i] != "070701"[i]) { uart_send_str("[Error] Invalid cpio magic number\n"); return; }

        vnode_t *new_vnode = nullptr;
    
        // cpio : header + file name + file data
        if (ramfs_init_create(root_vnode, &new_vnode, (char *)(cur_addr + sizeof(cpio_header_t))) != 0) { uart_send_str("[Error] Failed to create file in vfs\n"); return; }

        if (filesize > 0) { // file 有東西就要
            ((initramfs_internal_t *)new_vnode->internal)->size = filesize;
            ((initramfs_internal_t *)new_vnode->internal)->content = cur_addr + ((sizeof(cpio_header_t) + namesize + 3) & ~3); // Align to 4 bytes
        }

        cur_addr += ((sizeof(struct cpio_header) + namesize + 3) & ~3) + ((filesize + 3) & ~3);
        header = (struct cpio_header *)cur_addr;
    }
}



int ramfs_setup_mount(filesystem_t* fs, mount_t* mount) { uart_send_str("[Debug] ramfs_setup_mount \n");
    mount->fs = fs;
    mount->root->mount = mount;
    mount->root->v_ops = &initramfs_vops;
    mount->root->f_ops = &initramfs_fops;
    mount->root->parent = nullptr; 

    initramfs_internal_t *internal = alloc_byte(sizeof(initramfs_internal_t));
    mount->root->internal = internal;
    strcpy(internal->name, "initramfs"); // root directory name
    internal->size = 0;
    internal->content = nullptr;
    internal->child_count = 0;
    
    for (int i = 0; i < DIR_ENTRIES; ++i) {
        internal->dir_entries[i].vnode = nullptr;
        internal->dir_entries[i].name[0] = '\0';
    }
    ramfs_parse_init(); // 找下面的 file, 建立對應 vnode
    return 0;
}


filesystem_t* initramfs_init(void) { uart_send_str("[Debug] initramfs_init\n");
    filesystem_t* fs = alloc_byte(sizeof(filesystem_t));
    fs->name = "initramfs";
    fs->setup_mount = &ramfs_setup_mount;
    return fs;
}

