#include "allocate.h"
#include "uart.h"
#include "tmpfs.h"
#include "library.h"
#include "vfs.h"

int tmpfs_write(file_t* file, void* buf, unsigned int len);
int tmpfs_read(file_t* file, void* buf, unsigned int len);
int tmpfs_open(vnode_t* file_node, file_t** target);
int tmpfs_close(file_t* file);
static long tmpfs_lseek64(file_t* file, long offset, int whence);
file_operations_t tmpfs_fops = {
    .write = tmpfs_write,
    .read = tmpfs_read,
    .open = tmpfs_open,
    .close = tmpfs_close,
    .lseek64 = tmpfs_lseek64,
};

int tmpfs_lookup(vnode_t* dir_node, vnode_t** target, char* component_name);
int tmpfs_create(vnode_t* dir_node, vnode_t** target, char* component_name);
int tmpfs_mkdir(vnode_t* dir_node, vnode_t** target, char* component_name);
vnode_operations_t tmpfs_vops = {
    .lookup = tmpfs_lookup,
    .create = tmpfs_create,
    .mkdir = tmpfs_mkdir,
};



int tmpfs_write(file_t* file, void* buf, unsigned int len) { uart_send_str("[Debug] tmpfs_write \n");
    vnode_t* node = file->vnode;
    tmpfs_internal_t* internal = (tmpfs_internal_t*)node->internal;
    
    unsigned int write_end = (file->f_pos + len > MAX_FILE_SIZE)?
                     (MAX_FILE_SIZE - file->f_pos) : len;       
    memcpy((char*)internal->content + file->f_pos, buf, write_end); 
    file->f_pos += write_end;
    internal->size = file->f_pos; // 寫完要更新 file size
    return (int)write_end;
}

int tmpfs_read(file_t* file, void* buf, unsigned int len) { uart_send_str("[Debug] tmpfs_read\n");
    vnode_t* node = file->vnode;
    tmpfs_internal_t* internal = (tmpfs_internal_t*)node->internal;
    
    unsigned int read_end = (file->f_pos + len > internal->size) ? (internal->size - file->f_pos) : len;
    memcpy(buf, (char*)internal->content + file->f_pos, read_end);
    file->f_pos += read_end;
    return (int)read_end;
}

int tmpfs_open(vnode_t* file_node, file_t** target) { uart_send_str("[Debug] tmpfs_open\n");
    return 0; 
}

int tmpfs_close(file_t* file) { uart_send_str("[Debug] tmpfs_close\n");
    free(file);  
    return 0; 
}

static long tmpfs_lseek64(file_t* file, long offset, int whence) { uart_send_str("[Debug] tmpfs_lseek64\n");
    return 0;
}

int tmpfs_lookup(vnode_t* dir_node, vnode_t** target, char* component_name) { uart_send_str("[Debug] tmpfs_lookup\n");
    tmpfs_internal_t* internal = (tmpfs_internal_t*)dir_node->internal;
    // uart_send_str("[Debug] 1\n");
    for (int i = 0; i < DIR_ENTRIES; ++i) {
        if (!strcmp(internal->dir_entries[i].name, component_name)) {
            *target = internal->dir_entries[i].vnode;
            return 0; 
        }
    }
    // uart_send_str("[Debug] 2\n");
    *target = nullptr;
    return -1; 
}

int tmpfs_create(vnode_t* dir_node, vnode_t** target, char* component_name) { uart_send_str("[Debug] tmpfs_create\n");
    if (tmpfs_lookup(dir_node, target, component_name) == 0) {
        uart_send_str("[Error] File already exists\n");
        return -1; // File already exists
    }

    vnode_t* new_node = alloc_byte(sizeof(vnode_t));
    new_node->mount = nullptr;
    new_node->v_ops = &tmpfs_vops;
    new_node->f_ops = &tmpfs_fops;      
    new_node->parent = dir_node;
    new_node->internal = alloc_byte(sizeof(tmpfs_internal_t));

    tmpfs_internal_t* inter = (tmpfs_internal_t*)new_node->internal;
    inter->size = 0;
    inter->content = alloc_byte(MAX_FILE_SIZE);
    memset(inter->content, 0, MAX_FILE_SIZE); // Initialize content to zero
    inter->child_count = 0;
    strcpy(inter->name, component_name);

    tmpfs_internal_t* dir_inter = (tmpfs_internal_t*)dir_node->internal;
    int i;
    for (i = 0; i < DIR_ENTRIES; ++i) { // add the new file to the directory
        if (dir_inter->dir_entries[i].vnode == nullptr) {
            dir_inter->dir_entries[i].vnode = new_node;
            strcpy(dir_inter->dir_entries[i].name, component_name);
            dir_inter->child_count++;
            break;
        }
    }
    if (i == DIR_ENTRIES) {
        uart_send_str("[Error] Directory entry full\n");
        free(new_node->internal);
        free(new_node);
        return -1; // Directory entry full
    }
    *target = new_node; // Return the new file node
    return 0; // Create successful
}

int tmpfs_mkdir(vnode_t* dir_node, vnode_t** target, char* component_name) { uart_send_str("[Debug] tmpfs_mkdir\n");
    if (tmpfs_lookup(dir_node, target, component_name) == 0) {
        // uart_send_str("[Error] Directory already exists\n"); 先關掉
        return -1; 
    }

    vnode_t* new_vnode = alloc_byte(sizeof(vnode_t)); // 初始化新的 vnode
    new_vnode->mount = nullptr;
    new_vnode->v_ops = &tmpfs_vops;
    new_vnode->f_ops = &tmpfs_fops;      
    new_vnode->parent = dir_node;
    new_vnode->internal = alloc_byte(sizeof(tmpfs_internal_t));

    tmpfs_internal_t* new_internal = (tmpfs_internal_t*)new_vnode->internal;
    new_internal->size = 0;
    new_internal->content = nullptr;
    new_internal->child_count = 0;
    for (int i = 0; i < DIR_ENTRIES; ++i) {
        new_internal->dir_entries[i].vnode = nullptr;
        new_internal->dir_entries[i].name[0] = '\0';
    }
    strcpy(new_internal->name, component_name);

    tmpfs_internal_t* dir_internal = (tmpfs_internal_t*)dir_node->internal; // parent 目錄加一個
    int i;
    for (i = 0; i < DIR_ENTRIES; ++i) { 
        if (dir_internal->dir_entries[i].vnode == nullptr) {
            dir_internal->dir_entries[i].vnode = new_vnode;
            strcpy(dir_internal->dir_entries[i].name, component_name);
            dir_internal->child_count++;
            break;
        }
    }
    if (i == DIR_ENTRIES) {
        uart_send_str("[Error] Directory entry full\n");
        free(new_vnode->internal); // parent 目錄加不了, 要記得刪 new_vnode
        free(new_vnode);
        return -1; 
    }
    *target = new_vnode; 
    return 0; 
}

int tmpfs_setup_mount(filesystem_t* fs, mount_t* mount) { uart_send_str("[Debug] tmpfs_setup_mount \n");
    mount->fs = fs;
    mount->root->mount = mount;
    mount->root->v_ops = &tmpfs_vops;
    mount->root->f_ops = &tmpfs_fops;
    mount->root->parent = nullptr; 

    tmpfs_internal_t *internal = alloc_byte(sizeof(tmpfs_internal_t));
    mount->root->internal = internal;
    strcpy(internal->name, "tmpfs");
    internal->size = 0;
    internal->content = nullptr;
    internal->child_count = 0;
    
    for (int i = 0; i < DIR_ENTRIES; ++i) {
        internal->dir_entries[i].vnode = nullptr;
        internal->dir_entries[i].name[0] = '\0';
    }
    return 0; // 底下啥都沒有, 直接 return 就好
}



filesystem_t* tmpfs_init(void) { uart_send_str("[Debug] tmpfs_init\n");
    filesystem_t* fs = alloc_byte(sizeof(filesystem_t));
    fs->name = "tmpfs";
    fs->setup_mount = &tmpfs_setup_mount;
    return fs;
}