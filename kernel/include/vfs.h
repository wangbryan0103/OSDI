#ifndef VFS_H
#define VFS_H


#define MAX_PATH_LEN 255
#define MAX_COMPONENT_LEN 15
#define DIR_ENTRIES 16

#define O_CREAT  00000100 


typedef struct vnode {
  struct mount* mount;
  struct vnode_operations* v_ops;
  struct file_operations* f_ops;
  struct vnode* parent; 
  void *internal; // file system 不同, 有不同 internal
} vnode_t;


typedef struct file {
  struct vnode* vnode;
  unsigned int f_pos;  
  struct file_operations* f_ops;
  int flags;
} file_t;

typedef struct mount {
  struct vnode* root;
  struct filesystem* fs;
} mount_t;

typedef struct filesystem {
  char* name;
  int (*setup_mount)(struct filesystem* fs, struct mount* mount);
} filesystem_t;

typedef struct dir_entry {
    char name[MAX_COMPONENT_LEN + 1];
    struct vnode *vnode;
} dir_entry_t;


typedef struct file_operations {
  int (*write)(struct file* file, void* buf, unsigned int len);
  int (*read)(struct file* file, void* buf, unsigned int len);
  int (*open)(struct vnode* file_node, struct file** target);
  int (*close)(struct file* file);
  long (*lseek64)(struct file* file, long offset, int whence);
} file_operations_t;

typedef struct vnode_operations {
  int (*lookup)(struct vnode* dir_node, struct vnode** target,
                char* component_name);
  int (*create)(struct vnode* dir_node, struct vnode** target,
                char* component_name);
  int (*mkdir)(struct vnode* dir_node, struct vnode** target,
              char* component_name);
} vnode_operations_t;

extern struct mount* rootfs;
extern struct filesystem* fs_list[8];

void init_vfs(void);
int register_filesystem(struct filesystem* fs);
struct filesystem* find_filesystem(char* name);

// file operations
int vfs_open(char* pathname, int flags, struct file** target);
int vfs_close(struct file* file);
int vfs_write(struct file* file, void* buf, unsigned int len);
int vfs_read(struct file* file, void* buf, unsigned int len);

// file system operations
int vfs_mkdir(char* pathname);
int vfs_mount(char* target, char* filesystem);
int vfs_lookup(char* pathname, struct vnode** target);

int vfs_chdir(char* pathname);
void vfs_debug_print_tree(void);
#endif