#ifndef DTB_H
#define DTB_H


// header (5-2)
#define FDT_MAGIC      0xd00dfeed 

#define FDT_BEGIN_NODE 0x00000001 // structure block (5-4)
#define FDT_END_NODE   0x00000002
#define FDT_PROP       0x00000003
#define FDT_NOP        0x00000004
#define FDT_END        0x00000009

extern void* dtb_addr;

extern char* RAMDISK_BASE;
extern char* RAMDISK_END;

struct fdt_header {
    unsigned int magic;
    unsigned int totalsize;
    unsigned int off_dt_struct;
    unsigned int off_dt_strings;
    unsigned int off_mem_rsvmap;
    unsigned int version;
    unsigned int last_comp_version;
    unsigned int boot_cpuid_phys;
    unsigned int size_dt_strings;
    unsigned int size_dt_struct;
};

void initramfs_callback(char *prop_name, void *prop_data, unsigned int prop_len);

typedef void (*fdt_callback) (char* name,void* data, unsigned int size);

void fdt_traverse(fdt_callback initramfs_callback);

#endif