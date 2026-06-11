#ifndef _MMU_H_
#define _MMU_H_


#define TCR_CONFIG_REGION_48bit (((64 - 48) << 0) | ((64 - 48) << 16))
#define TCR_CONFIG_4KB ((0b00 << 14) |  (0b10 << 30))
#define TCR_CONFIG_DEFAULT (TCR_CONFIG_REGION_48bit | TCR_CONFIG_4KB)

#define MAIR_DEVICE_nGnRnE 0b00000000
#define MAIR_IDX_DEVICE_nGnRnE 0

#define MAIR_NORMAL_NOCACHE 0b01000100
#define MAIR_IDX_NORMAL_NOCACHE 1

#define PD_TABLE 0b11 // 指某個 page table entry 是指到下一層的 table
#define PD_BLOCK 0b01 // 指某個 page table entry 是指到某個 physical memory block
#define PD_PAGE  0b11 // 指某個 page table entry 是指到某個 physical memory page
#define PD_ACCESS (1 << 10)

#define BOOT_PGD_ATTR PD_TABLE
#define BOOT_PUD_ATTR (PD_ACCESS | (MAIR_IDX_DEVICE_nGnRnE << 2) | PD_BLOCK)

#define v2p(addr) (addr - 0xFFFF000000000000ULL) // map virtual address to physical address
#define p2v(addr) (addr + 0xFFFF000000000000ULL) // map physical address to virtual address


#define PGD_BASE  0x1000
#define PUD_BASE  0x2000
#define PMD1_BASE 0x3000
#define PMD2_BASE 0x4000



#define PMD_GRANULE     0x200000     // 2MB
#define PUD_GRANULE     0x40000000   // 1GB
#define PGD_GRANULE     0x8000000000 // 512GB

#define PD_USR_ACCESS (1 << 6)

#ifndef __ASSEMBLER__

void four_level_translation(void);
void mappage(unsigned long* PGD, unsigned long VA, unsigned long PA, unsigned long attr);
void map_peripheral(unsigned long *PGD);
void free_all_page_table(unsigned long* PGD_VA);

#endif

#endif
