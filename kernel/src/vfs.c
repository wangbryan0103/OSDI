#include "allocate.h"
#include "initramfs.h"
#include "uart.h"
#include "thread.h"
#include "tmpfs.h"
#include "library.h"
#include "vfs.h"

mount_t* rootfs;
filesystem_t* fs_list[8] = {nullptr};


static void print_level_space(int depth) {
    while (depth--) uart_send_str("  ");
}


// 取得 vnode 的 internal 區塊中「名稱」與「子目錄列表」的通用介面
static int fetch_node_info(vnode_t *node,
                        char **name,
                           dir_entry_t **entries,
                           unsigned int *child_cnt) {
    if (!node || !node->internal || !name || !entries || !child_cnt)
        return -1;

    filesystem_t* fs = node->mount ? node->mount->fs : nullptr;
    if (!fs || !fs->name) return -1;

    if (strcmp(fs->name, "tmpfs") == 0) {
        tmpfs_internal_t *meta = (tmpfs_internal_t *)node->internal;
        *name      = meta->name;
        *entries   = meta->dir_entries;
        *child_cnt = meta->child_count;
        return 0;
    }
    if (strcmp(fs->name, "initramfs") == 0) {
        initramfs_internal_t *meta = (initramfs_internal_t *)node->internal;
        *name      = meta->name;
        *entries   = meta->dir_entries;
        *child_cnt = meta->child_count;
        return 0;
    }

    *name = "(unknown)"; // 其他檔案系統：直接顯示 unknown，不遞迴
    *entries = nullptr;
    *child_cnt = 0;
    return 0;
}

// dfs 列印 vnode 子樹 
static void dfs_print(vnode_t *node, int depth) {
    char     *name;
    dir_entry_t    *entries;
    unsigned int    child_cnt;

    if (fetch_node_info(node, &name, &entries, &child_cnt) != 0)
        return;

    
    print_level_space(depth);
    if (name[0] == '\0')
        uart_send_str("/\n"); // 根目錄名稱通常是 ""，改印 "/" 比較易讀
    else {
        uart_send_str(name); uart_send_str("\n");
    }

    for (unsigned int i = 0; i < child_cnt; ++i) // 遞迴列印子項目
        if (entries[i].vnode)
            dfs_print(entries[i].vnode, depth + 1);
}

// 印整棵樹
void vfs_debug_print_tree(void) {
    uart_send_str("========== VFS Tree ==========\n");
    if (rootfs && rootfs->root)
        dfs_print(rootfs->root, 0);
    else
        uart_send_str("(rootfs not initialised)\n");
    uart_send_str("==========   End   ==========\n");
}



// ========================================================================================================================
//                                                  start
// ========================================================================================================================


int register_filesystem(filesystem_t* filesystem) {
    if (find_filesystem(filesystem->name) != nullptr) { return -1; } // 已經註冊過
    for (int i = 0; i < 8; ++i) {
        if (fs_list[i] == nullptr) { // 找一個沒註冊的位置給他
            fs_list[i] = filesystem;
            return 0; 
        }
    }
    uart_send_str("[Error] find_filesystem : file system list FULL\n");
    return -1; // 沒多的 fs 位置
}

filesystem_t* find_filesystem(char* name) {
    for (int i = 0; i < 8; ++i) {
        if (fs_list[i] != nullptr && !strcmp(fs_list[i]->name, name)) return fs_list[i];
    }
    return nullptr;
}


void init_vfs() { uart_send_str("[Debug] init_vfs\n");
    
    filesystem_t* tmpfs = tmpfs_init();
    if (tmpfs == nullptr)                { uart_send_str("[Error] init_vfs : tmpfs init FAIL\n");     return; }
    if (register_filesystem(tmpfs) != 0) { uart_send_str("[Error] init_vfs : register tmpfs FAIL\n"); return; }

    rootfs = alloc_byte(sizeof(mount_t));
    if (rootfs == nullptr)               { uart_send_str("[Error] init_vfs : allocate rootfs mount memory FAIL\n"); }
    
    rootfs->root = alloc_byte(sizeof(vnode_t));
    tmpfs->setup_mount(tmpfs, rootfs);
    
    vfs_mkdir("/initramfs");
    
    vnode_t* initramfs_root = nullptr;
    if (vfs_lookup("/initramfs", &initramfs_root) != 0) { uart_send_str("[Error] init_vfs : lookup initramfs FAIL\n"); return; }
    
    if (register_filesystem(initramfs_init()) != 0)     { uart_send_str("[Error] init_vfs : register initramfs FAIL\n"); }
    
    mount_t* initramfs_mount = alloc_byte(sizeof(mount_t));
    if (initramfs_mount == nullptr) { uart_send_str("[Error] init_vfs : allocate initramfs mount memory FAIL\n"); }
    
    filesystem_t* initramfs = find_filesystem("initramfs");
    if (initramfs == nullptr)       { uart_send_str("[Error] init_vfs : connot find initramfs in list\n"); }
    
    initramfs_mount->root = initramfs_root;
    initramfs->setup_mount(initramfs, initramfs_mount);
    // vfs_debug_print_tree();
}   


int vfs_open(char* pathname, int flags, file_t** target) { uart_send_str("[Debug] vfs_open\n");
    vnode_t* open_vnode = nullptr;
    if (vfs_lookup(pathname, &open_vnode) != 0) { 
        if (flags & O_CREAT) { // 有 Create 的 flag 才可以建立新的 vnode
            
            char origin_path[MAX_PATH_LEN]; // 要先拆出 "原先的path" 和 "要新建立的name"
            memset(origin_path, 0, MAX_PATH_LEN);
            char new_name[MAX_COMPONENT_LEN + 1];
            memset(new_name, 0, MAX_COMPONENT_LEN + 1);

            char *component_end_slash = pathname + strlen(pathname) - 1; // 從 pathname 尾巴找最後的 "/"
            while (component_end_slash >= pathname && *component_end_slash != '/') component_end_slash--;
            
            strncpy(origin_path, pathname, component_end_slash - pathname); // 分別複製給兩個
            strcpy(new_name, component_end_slash + 1);
            // strncpy(new_name   , component_end_slash + 1, strlen(component_end_slash + 1));
            
            vnode_t* parent_vnode = nullptr; // 找 new_vnode 要放哪
            if (!strcmp(origin_path, "")) parent_vnode = rootfs->root; 
            else {
                if (vfs_lookup(origin_path, &parent_vnode) != 0) {
                    uart_send_str("[Error] vfs_open : Parent directory not found\n");
                    return -1; 
                }
            }
            if (parent_vnode->mount != nullptr) // parent 若是 mount 要轉給 mount->root
                parent_vnode = parent_vnode->mount->root; 

            parent_vnode->v_ops->create(parent_vnode, &open_vnode, new_name); // parent 生一個 vnode
        } else {
            uart_send_str("[Error] vfs_open : File not found, and flag not allow Create\n");
            return -1; // 找不到也不能生
        }
    }
    *target = alloc_byte(sizeof(file_t)); // 確定 open_vnode 存在, 開給 file_handler
    if (*target == nullptr) { uart_send_str("[Error] vfs_open : file_t alloc fail\n"); return -1; }
    (*target)->flags = flags;
    (*target)->f_pos = 0;
    (*target)->vnode = open_vnode;
    (*target)->f_ops = open_vnode->f_ops;
    return 0;
}

int vfs_close(file_t* file) { uart_send_str("[Debug] vfs_close\n"); return file->f_ops->close(file); }

int vfs_write(file_t* file, void* buf, unsigned int len) { uart_send_str("[Debug] vfs_write\n"); return file->f_ops->write(file, buf, len); }

int vfs_read(file_t* file, void* buf, unsigned int len) { uart_send_str("[Debug] vfs_read\n"); return file->f_ops->read(file, buf, len); }


int vfs_mkdir(char* pathname) { uart_send_str("[Debug] vfs_mkdir\n");
    char origin_path[MAX_PATH_LEN]; 
    char new_name[MAX_COMPONENT_LEN + 1];
    memset(origin_path, 0, MAX_PATH_LEN);
    memset(new_name, 0, MAX_COMPONENT_LEN + 1);

    vnode_t* parent_vnode = nullptr;
    vnode_t* child_vnode = nullptr;
    char *component_end_slash = pathname + strlen(pathname) - 1; 
    while (component_end_slash >= pathname && *component_end_slash != '/') component_end_slash--; // 從 pathname 尾巴找最後的 "/"
    
    strncpy(origin_path, pathname, component_end_slash - pathname); // 拆開目錄和新 file
    // strncpy(new_name, component_end_slash + 1, strlen(component_end_slash + 1));
    strcpy(new_name, component_end_slash + 1);
    
    vfs_lookup(origin_path, &parent_vnode); // 找到目錄的 vnode
    if (parent_vnode == nullptr) { uart_send_str("[Error] vfs_mkdir : Parent directory not found\n"); return -1; }

    return parent_vnode->v_ops->mkdir(parent_vnode, &child_vnode, new_name); // 根據 parent vnode 的 v_ops 生目錄 vnode
}

int vfs_mount(char* target, char* filesystem) { uart_send_str("[Debug] vfs_mount\n");
    
    filesystem_t* fs = find_filesystem(filesystem); // 根據 name 找到 file system
    if (fs == nullptr) { uart_send_str("[Error] vfs_mount : File system not found\n"); return -1; }

    vnode_t* vnode = nullptr; // 根據 name 找到要做 mount 的 vnode
    if (vfs_lookup(target, &vnode) != 0) { uart_send_str("[Error] vfs_mount : vnode (wanna mount) not found\n"); return -1; }

    mount_t* new_mount = alloc_byte(sizeof(mount_t));
    if (new_mount == nullptr) { uart_send_str("[Error] vfs_mount : Allocate mount memory FAIL\n"); return -1; }
    
    vnode->mount = new_mount; 

    new_mount->root = alloc_byte(sizeof(vnode_t));
    fs->setup_mount(fs, new_mount);
    return 0; 
}

int vfs_lookup(char* pathname, vnode_t** result_vnode) { uart_send_str("[Debug] vfs_lookup\n");

    char component[MAX_COMPONENT_LEN + 1];
    vnode_t* current_vnode;
    vnode_t* next_vnode;
    
    if (pathname == nullptr || result_vnode == nullptr) { uart_send_str("[Error] pathname or result_vnode is nullptr\n"); return -1; }
    
    *result_vnode = nullptr; // 初始化先指到 nullptr

    if (!strcmp(pathname, "/") || !strcmp(pathname, "")) { // 若 path 是 rootfs
        if (rootfs == nullptr || rootfs->root == nullptr) { uart_send_str("[Error] Root filesystem not init\n"); return -1; }
        *result_vnode = rootfs->root; // 有初始化, result 是 root
        return 0; 
    }

    if (pathname[0] == '/') { // 絕對路徑
        if (rootfs == nullptr || rootfs->root == nullptr) { uart_send_str("[Error] Root filesystem not init\n"); return -1; }
        current_vnode = rootfs->root; // 有初始化, curr 先設 root
    } 
    else { // 相對路徑
        thread_t* curr_thr = (thread_t*) get_current();
        if (curr_thr == nullptr || curr_thr->cwd == nullptr) { uart_send_str("[Error] cwd not setting\n"); return -1; }
        current_vnode = curr_thr->cwd; // curr 設當前 cwd
    }
    *result_vnode = current_vnode; // 未完成的 vnode
    
    char *component_begin;
    char *component_end;

    component_begin = pathname;
    while (*component_begin != '\0') { // component_begin 走完整個 pathname

        while (*component_begin == '/') component_begin++; // 跳過 '/'
        if (*component_begin == '\0') break;    // 跳過 '/' 之後可能是 '\0'

        for(component_end = component_begin; *component_end != '/' && *component_end != '\0'; component_end++) {;} // component_end 走到下一段
        unsigned int len = component_end - component_begin;
        if (len > MAX_COMPONENT_LEN) { uart_send_str("[Error] Component is too long\n"); *result_vnode = nullptr; return -1; }

        for (unsigned int i = 0; i < len; ++i) component[i] = component_begin[i]; // 給 component
        component[len] = '\0';

        if (!strcmp(component, ".")) {;}      // 不變
        else if (!strcmp(component, "..")) {  // 上一個
            if (current_vnode == rootfs->root) {;} 
            else if (current_vnode->parent != nullptr) current_vnode = current_vnode->parent;
            else uart_send_str("[Error] \"..\" but no parent vnode\n");
            *result_vnode = current_vnode;
        }
        else {  // 正常 component name

            // 是 mount 要跳到該 fs 的 root
            if (current_vnode->mount != nullptr)  current_vnode = current_vnode->mount->root; 
            if (current_vnode->v_ops == nullptr || current_vnode->v_ops->lookup == nullptr) { uart_send_str("[Error] v_op or lookup is not implemented\n"); *result_vnode = nullptr; return -1; }
            
            // 下一的 component 是否找得到
            if (current_vnode->v_ops->lookup(current_vnode, &next_vnode, component) != 0) { *result_vnode = nullptr;  return -1; }

            current_vnode = next_vnode;
            *result_vnode = current_vnode;
        }
        component_begin = component_end;
    }
    return 0; 
}

int vfs_chdir(char* pathname) { uart_send_str("[Debug] vfs_chdir \n");
    vnode_t* vnode = nullptr;
    if (vfs_lookup(pathname, &vnode) != 0) { uart_send_str("Directory not found\n"); return -1; }
    thread_t* curr_thr = (thread_t*) get_current();    
    curr_thr->cwd = vnode;
    return 0; 
}
