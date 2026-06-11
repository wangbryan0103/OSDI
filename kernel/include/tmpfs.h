#ifndef TMPFS_H
#define TMPFS_H


#include "vfs.h"

#define MAX_FILE_SIZE 4096

typedef struct tmpfs_internal {
    struct vnode *parent;
    unsigned int child_count;
    char name[MAX_COMPONENT_LEN + 1];
    dir_entry_t dir_entries[DIR_ENTRIES];
    unsigned int size;
    void *content;
} tmpfs_internal_t; 

filesystem_t *tmpfs_init(void);

#endif