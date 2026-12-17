; Luma stage one. SeaBIOS starts the boot disk at physical 0000:7c00.
bits 16
org 0x7c00
    jmp 0:start
start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    cld
    sti
    mov [disk], dl
    mov bx, 3
.try:
    mov dl, [disk]
    mov si, dap
    mov word [dap+2], 16
    mov ah, 0x42
    int 0x13
    jnc .loaded
    xor ah, ah
    mov dl, [disk]
    int 0x13
    dec bx
    jnz .try
    mov si, error
.print:
    lodsb
    test al, al
    jz .stop
    mov ah, 0x0e
    mov bx, 7
    int 0x10
    jmp .print
.stop:
    cli
    hlt
    jmp .stop
.loaded:
    mov dl, [disk]
    jmp 0:0x8000

align 4
dap:
    db 16, 0
    dw 16, 0x8000, 0
    dq 1
disk db 0
error db 'Luma: cannot read second stage',0
times 510-($-$$) db 0
dw 0xaa55
