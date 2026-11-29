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

LDFLAGS = -m elf_i386 -T $(LINKER) --build-id=none --no-warn-rwx-segments

KERNEL_SECTORS = 64

# Source files
BOOT_ASM = boot/boot.asm
KERNEL_C = kernel/kernel.c
LINKER   = kernel/linker.ld

# Build output
BUILD = build
IMAGE = $(BUILD)/os.img

all: $(IMAGE)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/boot.bin: $(BOOT_ASM) | $(BUILD)
	$(NASM) -f bin $< -o $@

$(BUILD)/kernel.o: $(KERNEL_C) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(BUILD)/kernel.o $(LINKER)
	$(LD) $(LDFLAGS) -o $@ $<

$(BUILD)/kernel.bin: $(BUILD)/kernel.elf
	$(OBJCOPY) -O binary $< $@
	truncate -s $$(( $(KERNEL_SECTORS) * 512 )) $@

$(IMAGE): $(BUILD)/boot.bin $(BUILD)/kernel.bin
	cat $^ > $@
	@echo "Built $(IMAGE): $$(stat -c %s $@) bytes"

run: $(IMAGE)
	$(QEMU) -drive format=raw,file=$<

clean:
	rm -rf $(BUILD)

.PHONY: all run clean
