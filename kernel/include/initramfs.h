#ifndef INITRAMFS_H
#define INITRAMFS_H


#include "vfs.h"

typedef struct initramfs_internal {
    char name[MAX_COMPONENT_LEN + 1];
    unsigned int size;
    void *content;

    dir_entry_t dir_entries[DIR_ENTRIES]; // Fixed size for simplicity
    unsigned int child_count; // Number of entries in dir_entries
} initramfs_internal_t; 

filesystem_t *initramfs_init(void);

#endif