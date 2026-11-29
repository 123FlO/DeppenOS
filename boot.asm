; ------------------------------------------------------------
; MiniOS Bootloader
;
; Loaded by the BIOS at 0x7C00. Reads the kernel starting at
; LBA 1, enables the A20 line, switches to 32-bit protected
; mode and jumps into the C kernel.
;
; Build:  nasm -f bin boot.asm -o boot.bin
; ------------------------------------------------------------
[bits 16]
[org 0x7c00]

KERNEL_LBA      equ 1
KERNEL_SECTORS  equ 64          ; 64 * 512 bytes = 32 KiB kernel
KERNEL_SEGMENT  equ 0x1000      ; segment -> physical 0x10000
KERNEL_ENTRY    equ 0x10000
STACK_TOP       equ 0x90000

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    sti

    mov [boot_drive], dl

    mov si, msg_loading
    call print

    ; Check whether the BIOS supports LBA extensions (INT 13h, AH=41h)
    mov ah, 0x41
    mov bx, 0x55aa
    mov dl, [boot_drive]
    int 0x13
    jc disk_error
    cmp bx, 0xaa55
    jne disk_error

    ; Load the kernel using a Disk Address Packet
    mov word [dap_count], KERNEL_SECTORS
    mov word [dap_offset], 0
    mov word [dap_segment], KERNEL_SEGMENT
    mov dword [dap_lba], KERNEL_LBA
    mov si, dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    mov si, msg_ok
    call print

    ; Enable the A20 line (fast A20 gate)
    in al, 0x92
    or al, 0x02
    and al, 0xfe
    out 0x92, al

    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 0x1
    mov cr0, eax
    jmp 0x08:protected_mode

disk_error:
    mov si, msg_error
    call print
.hang:
    hlt
    jmp .hang

; Print a string in BIOS teletype mode, SI = pointer to string
print:
    mov ah, 0x0e
.next:
    lodsb
    test al, al
    jz .done
    int 0x10
    jmp .next
.done:
    ret

; ------------------------------------------------------------
[bits 32]
protected_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, STACK_TOP

    call KERNEL_ENTRY
.hang:
    cli
    hlt
    jmp .hang

; ------------------------------------------------------------
[bits 16]
align 8
dap:
    db 0x10            ; size of the packet
    db 0
dap_count:
    dw 0
dap_offset:
    dw 0
dap_segment:
    dw 0
dap_lba:
    dq 0

msg_loading: db "MiniOS: Loading kernel...", 13, 10, 0
msg_ok:      db "MiniOS: Entering protected mode...", 13, 10, 0
msg_error:   db "MiniOS: Disk read error!", 13, 10, 0
boot_drive:  db 0

align 8
gdt_start:
    dq 0x0000000000000000   ; null descriptor
    dq 0x00cf9a000000ffff   ; code segment, base 0, limit 4 GiB, 32 bit
    dq 0x00cf92000000ffff   ; data segment, base 0, limit 4 GiB
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

times 510-($-$$) db 0
dw 0xaa55
