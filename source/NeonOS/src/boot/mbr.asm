; =============================================================================
; NeonOS x86_64 - Stage 1 Master Boot Record (MBR)
; Loaded by BIOS at 0x0000:0x7C00 (512 bytes)
; Loads Stage 2 (8 sectors at LBA 1..8) to 0x0000:0x7E00 and jumps to it.
; =============================================================================

[BITS 16]
[ORG 0x7C00]

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    ; Save BIOS boot drive number
    mov [boot_drive], dl

    ; Set clean 80x25 text mode initially for early diagnostics if needed
    mov ax, 0x0003
    int 0x10

    ; Load Stage 2 using BIOS INT 13h Extensions (LBA Read)
    mov si, dap_stage2
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    ; Jump to Stage 2 at 0x0000:0x7E00 with boot drive in DL
    mov dl, [boot_drive]
    jmp 0x0000:0x7E00

disk_error:
    mov si, msg_err
.print_loop:
    lodsb
    test al, al
    jz .halt
    mov ah, 0x0E
    mov bh, 0x00
    mov bl, 0x0C
    int 0x10
    jmp .print_loop
.halt:
    cli
    hlt
    jmp .halt

boot_drive: db 0
msg_err:    db "NeonOS MBR: Disk read error!", 0

align 4
dap_stage2:
    db 0x10             ; Size of DAP (16 bytes)
    db 0x00             ; Reserved
    dw 8                ; Number of sectors to read (4 KB Stage 2)
    dw 0x7E00           ; Destination offset
    dw 0x0000           ; Destination segment
    dq 1                ; Starting LBA (sector 1)

; Pad to 510 bytes and add MBR boot signature
times 510 - ($ - $$) db 0
dw 0xAA55
