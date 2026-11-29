# MiniOS

A minimal 32-bit operating system without a GUI: a NASM bootloader and a kernel
written in C. The kernel runs in protected mode, writes to VGA text mode and
reads the PS/2 keyboard. A small shell is included as well.

Everything is in English except the intentionally German `mittag` command.

## Requirements

- `nasm`
- `gcc` with 32-bit support (`gcc-multilib` on Debian/Ubuntu)
- `binutils` (`ld`, `objcopy`)
- `make`
- `qemu-system-i386` to try it out

## Build and run

```sh
make        # builds build/os.img (boot sector + kernel)
make run    # boots build/os.img in QEMU
make clean  # removes the build/ directory
```

`build/os.img` is a raw disk image. You can also start it with
`qemu-system-i386 -drive format=raw,file=build/os.img` or on real hardware /
in VirtualBox.

Over VNC (fish shell):

```fish
source scripts/bootrun.fish
funcsave bootrun
bootrun            # builds build/os.img and shows it via VNC :0
```

## Shell commands

| Command       | Effect                              |
|---------------|-------------------------------------|
| `help`        | Show the command list               |
| `clear`       | Clear the screen                    |
| `echo <text>` | Print text                          |
| `info`        | Show CPU, video and memory info     |
| `date`        | Show today's date and time (Austria) |
| `mittag`      | Ask the lunch question (German)     |
| `reboot`      | Reboot the machine                  |
| `shutdown`    | Power off the machine (ACPI)        |
| `halt`        | Halt the CPU                        |

`mittag` prints `Habts scho Mittag gessen? [Y/N]` and answers `y` with `:)`
and `n` with `:(`.

`date` reads the CMOS real-time clock and prints the date,
the weekday and the time in Austria, including CET/CEST summer time.

The keyboard uses the German QWERTZ layout (scancode set 1); Shift and AltGr
are supported.

## Structure

```
boot/
  boot.asm      16-bit bootloader: loads the kernel from LBA 1 to 0x10000,
                enables A20, loads the GDT and enters protected mode
kernel/
  kernel.c      32-bit kernel: VGA console, keyboard driver, shell (freestanding)
  linker.ld     linker script: kernel at 0x10000, _start entry section first
build/          build output (created by make): boot.bin, kernel.o,
                kernel.elf, kernel.bin, os.img
scripts/
  bootrun.fish  fish function: build and run the image over VNC
Makefile        build: boot/boot.asm + kernel/ -> build/os.img
README.md
```

### Boot sequence

1. The BIOS loads the 512-byte boot sector to `0x7C00` and jumps there.
2. The bootloader reads 64 sectors starting at LBA 1 to `0x10000` using
   `INT 13h, AH=42h` (LBA).
3. A20 is enabled through the fast A20 gate (port `0x92`).
4. The GDT with flat code/data segments is loaded, the PE bit in `CR0` is set
   and a far jump switches to 32-bit code.
5. The stack is set to `0x90000`, then `_start` in the C kernel is called.
6. `_start` zeroes `.bss` and calls `kernel_main()`.

The kernel is freestanding: no libc, only `stddef.h`/`stdint.h`; all I/O goes
through port I/O and the VGA memory at `0xB8000`.

## Limits and next steps

- German keyboard layout with umlauts, no arrow keys or command history.
- No memory manager, no interrupts (IDT), no multitasking, no filesystem.
  The keyboard is polled.
- The kernel is always loaded with 64 sectors (32 KiB). If it grows beyond
  that, adjust `KERNEL_SECTORS` in `boot.asm` and the kernel size in
  `Makefile`/`linker.ld`.

Useful next steps: an IDT plus PIT for real timing, a heap allocator, paging,
a simple in-memory filesystem or a serial driver for logging.
