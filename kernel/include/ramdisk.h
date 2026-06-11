#ifndef RAMDISK_H 
#define RAMDISK_H



#define CPIO_MAGIC "070701" // tell us : it is New ASCII Format Cpio format

#define USER_PROGRAM_LOAD_ADDR 0x200000
#define USER_STACK_SIZE 0x2000

#define HEADER_SIZE 110


extern char* RAMDISK_BASE;
extern char* RAMDISK_END;


typedef struct cpio_header {
   char    c_magic[6];      // 檔案頭識別碼 (固定為 "070701"，代表 newc 格式)
   char    c_ino[8];        // inode 號碼 (用於檔案系統識別檔案)
   char    c_mode[8];       // 檔案模式 (類似於 Unix 權限，如 0755 表示 rwxr-xr-x)
   char    c_uid[8];        // 使用者 ID (檔案擁有者)
   char    c_gid[8];        // 群組 ID (檔案擁有群組)
   char    c_nlink[8];      // 硬連結數量 (檔案被幾個目錄引用)
   char    c_mtime[8];      // 最後修改時間 (Unix 時間戳，單位為秒)
   char    c_filesize[8];   // 檔案大小 (若為目錄則為 0)
   char    c_devmajor[8];   // 主設備號 (僅適用於裝置檔案，如 `/dev/null`)
   char    c_devminor[8];   // 次設備號 (僅適用於裝置檔案)
   char    c_rdevmajor[8];  // 若為字元或區塊設備檔案，則此欄位代表裝置的主設備號
   char    c_rdevminor[8];  // 若為字元或區塊設備檔案，則此欄位代表裝置的次設備號
   char    c_namesize[8];   // 檔案名稱長度 (包含結尾的 `\0`)
   char    c_check[8];      // 檔案校驗碼 (newc 格式固定填 0，沒有實際用途)
} cpio_header_t;


typedef struct cpio_file {
    char* name;
    char* data;
    int size;
} cpio_file_t;

void ramdisk_ls();
void ramdisk_cat(char*);
struct cpio_file get_file(char*);
void run_user_program(char* program_name);

#endif