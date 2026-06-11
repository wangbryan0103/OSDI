AARCH64_TOOLCHAIN = aarch64-linux-gnu

CFLAGS = -Wall -nostdlib -ffreestanding -I../kernel/include -I../common/include
LDFLAGS = -T boot.ld

ASM_SRCS = $(wildcard *.S)
C_SRCS = $(wildcard *.c)


ASM_OBJS = $(ASM_SRCS:.S=.o)
C_OBJS = $(C_SRCS:.c=.o)


COMMON_OBJS = $(wildcard ../common/build/*.o)

TARGET = bootloader

all: $(TARGET).img


$(TARGET).img: $(TARGET).elf
	$(AARCH64_TOOLCHAIN)-objcopy -O binary $< $@


$(TARGET).elf: $(ASM_OBJS) $(C_OBJS) $(COMMON_OBJS)
	$(AARCH64_TOOLCHAIN)-ld $(LDFLAGS) $^ -o $@


%.o: %.S
	$(AARCH64_TOOLCHAIN)-as $< -o $@


%.o: %.c
	$(AARCH64_TOOLCHAIN)-gcc $(CFLAGS) -c $< -o $@

clean:
	rm -f *.o *.elf *.img

run:

	qemu-system-aarch64 -M raspi3b -kernel bootloader.img -dtb ../bcm2710-rpi-3-b-plus.dtb -initrd ../initramfs.cpio -serial null -serial pty