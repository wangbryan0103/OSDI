socat - file:/dev/pts/10,raw,echo=0
sudo python3 send_kernel.py
qemu-system-aarch64 -M raspi3b -kernel bootloader.img -serial null -serial pty