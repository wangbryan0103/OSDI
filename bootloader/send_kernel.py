import os
import time
import struct
import serial
import sys  

def compute_checksum(file_path):   
    checksum = 0
    with open(file_path, "rb") as f:
        while chunk := f.read(1024):
            for c in chunk:
                checksum ^= c 
    return checksum

def transfer_data(port, file_path, baudrate=115200, chunk_size=500, delay=1.0):
    try:
        file_size = os.path.getsize(file_path)
        checksum = compute_checksum(file_path) 
        header = struct.pack('<III', 0x544F4F42, file_size, checksum)  # 定義 header 結構 (3 個 unsigned int)

        with open(port, "w") as tty:  # 等到 port 丟 "!" 才開始看 transfer data 
            tty.write("!")
        time.sleep(1)


        with serial.Serial(port, baudrate, timeout=1) as ser:
            ser.write(header) # 先送 header
            time.sleep(3)

            with open(file_path, "rb") as file:  # 用 read binary 打開 kernel file
                for chunk in iter(lambda: file.read(chunk_size), b""):   # 每次讀 500 bytes 直到 read 回傳 b""
                    ser.write(chunk)
                    time.sleep(delay if len(chunk) >= chunk_size else 0)

        print("[Info] Kernel transfer done")

    except Exception as e:
        print(f"[Error] Unexpected error: {e}")



if __name__ == "__main__":
    
    if len(sys.argv) < 2:
        print("[Error] : invalid command")
        sys.exit(1)

    serial_number = sys.argv[1]
    SERIAL_PORT = f"/dev/tty{serial_number}"
    print(f"[Info] Serial Port: {SERIAL_PORT}")

    FILE_PATH = "../kernel/build/kernel8.img"
    transfer_data(SERIAL_PORT, FILE_PATH)
    