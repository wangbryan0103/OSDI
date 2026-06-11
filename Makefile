
.PHONY: all clean bootloader kernel common initramfs user

all: common bootloader kernel 

# === Common ===
COMMON_DIR_NAME = common
COMMON_SRC_DIR = $(COMMON_DIR_NAME)/src
COMMON_INCLUDE_DIR = $(COMMON_DIR_NAME)/include
COMMON_BUILD_DIR = $(COMMON_DIR_NAME)/build

COMMON_SRCS := $(wildcard $(COMMON_SRC_DIR)/*.c)
COMMON_OBJS := $(patsubst $(COMMON_SRC_DIR)/%.c, $(COMMON_BUILD_DIR)/%.o, $(COMMON_SRCS))

common: $(COMMON_OBJS)

$(COMMON_BUILD_DIR)/%.o: $(COMMON_SRC_DIR)/%.c | $(COMMON_BUILD_DIR)
	aarch64-linux-gnu-gcc -Wall -nostdlib -ffreestanding -I$(COMMON_INCLUDE_DIR) -c $< -o $@

$(COMMON_BUILD_DIR):
	mkdir -p $(COMMON_BUILD_DIR)

bootloader:
	$(MAKE) -C bootloader

kernel:
	$(MAKE) -C kernel

# === User program ===
AS = aarch64-linux-gnu-as
LD = aarch64-linux-gnu-ld
OBJCOPY = aarch64-linux-gnu-objcopy

USER_SRC = user.S
USER_OBJ = user.o
USER_ELF = user.elf
USER_BIN = user.bin
USER_ADDR = 0x0

user: $(USER_BIN)

$(USER_OBJ): $(USER_SRC)
	$(AS) $(USER_SRC) -o $(USER_OBJ)

$(USER_ELF): $(USER_OBJ)
	$(LD) -Ttext=$(USER_ADDR) -o $(USER_ELF) $(USER_OBJ)

$(USER_BIN): $(USER_ELF)
	$(OBJCOPY) -O binary $(USER_ELF) $(USER_BIN)

# === Initramfs ===
ROOTFS_DIR = rootfs
INITRAMFS = initramfs.cpio

initramfs: $(INITRAMFS)

$(ROOTFS_DIR)/user.bin: user
	mkdir -p $(ROOTFS_DIR)
	cp $(USER_BIN) $(ROOTFS_DIR)/user.bin

$(INITRAMFS): $(ROOTFS_DIR)/user.bin
	cd $(ROOTFS_DIR) && find . | cpio -o --format=newc > ../$(INITRAMFS)

# === Clean ===
clean:
	rm -rf $(COMMON_BUILD_DIR)/*.o
	$(MAKE) -C bootloader clean
	$(MAKE) -C kernel clean
	rm -rf $(ROOTFS_DIR)/user.bin

# === Run ===
run_bootloader:
	$(MAKE) -C bootloader run

run:
	$(MAKE) -C kernel run
