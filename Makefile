CC      = gcc
NASM    = nasm
LD      = ld
OBJCOPY = objcopy
QEMU    = qemu-system-i386

CFLAGS  = -m32 -std=gnu11 -O2 -g \
          -ffreestanding -fno-pie -fno-stack-protector -fno-builtin \
          -fno-tree-loop-distribute-patterns \
          -mno-sse -mno-mmx -mno-80387 -msoft-float \
          -Wall -Wextra

LDFLAGS = -m elf_i386 -T linker.ld --build-id=none --no-warn-rwx-segments

KERNEL_SECTORS = 64

all: os.img

boot.bin: boot.asm
	$(NASM) -f bin $< -o $@

kernel.o: kernel.c
	$(CC) $(CFLAGS) -c $< -o $@

kernel.elf: kernel.o linker.ld
	$(LD) $(LDFLAGS) -o $@ kernel.o

kernel.bin: kernel.elf
	$(OBJCOPY) -O binary $< $@
	truncate -s $$(( $(KERNEL_SECTORS) * 512 )) $@

os.img: boot.bin kernel.bin
	cat boot.bin kernel.bin > $@
	@echo "Built os.img: $$(stat -c %s $@) bytes"

run: os.img
	$(QEMU) -drive format=raw,file=os.img

clean:
	rm -f boot.bin kernel.o kernel.elf kernel.bin os.img

.PHONY: all run clean
