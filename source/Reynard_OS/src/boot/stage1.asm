; Reynard OS - stage 1 (MBR). Loads stage 2 from LBA 1 using INT 13h extensions.
bits 16
org 0x7C00
%ifndef STAGE2_SECTORS
%define STAGE2_SECTORS 8
%endif

    jmp 0:init
init:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    cld
    mov [drive], dl

    mov ah, 0x41                ; EDD present?
    mov bx, 0x55AA
    int 0x13
    jc  fail
    cmp bx, 0xAA55
    jne fail

    mov si, dap
    mov ah, 0x42
    mov dl, [drive]
    int 0x13
    jc  fail
    cmp dword [0x8000], 'RNRD'
    jne fail
    mov dl, [drive]
    jmp 0:0x8004

fail:
    mov si, msg
.next:
    lodsb
    test al, al
    jz  .halt
    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp .next
.halt:
    hlt
    jmp .halt

msg   db "Reynard OS: cannot read boot disk", 0
drive db 0
align 4
dap:  db 16, 0
      dw STAGE2_SECTORS
      dw 0x8000, 0
      dq 1

times 446-($-$$) db 0
; One active partition describing the whole image (some BIOSes insist on it).
      db 0x80, 0, 2, 0, 0xDA, 0xFE, 0xFF, 0xFF
      dd 1
      dd 20479
times 510-($-$$) db 0
      dw 0xAA55
