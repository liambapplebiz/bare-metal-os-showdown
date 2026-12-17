; Reynard OS - stage 2. Real mode -> VBE graphics -> protected mode -> long mode.
;
;   0x01000-0x06FFF  boot page tables (PML4, PDPT, 4 x PD, identity 4 GiB)
;   0x08000-0x09FFF  this code
;   0x0A000          BootInfo, 0x0A100 E820 entries
;   0x0B000          VBE controller / mode info scratch
;   0x10000-0x8FFFF  kernel bounce buffer (copied to 1 MiB in long mode)
bits 16
org 0x8000
%ifndef KERNEL_SECTORS
%define KERNEL_SECTORS 1
%endif
%ifndef KERNEL_LBA
%define KERNEL_LBA 9
%endif

BOOTINFO equ 0xA000
E820BUF  equ 0xA100
VBEINFO  equ 0xB000
MODEINFO equ 0xB200

    db 'RNRD'
entry:
    mov [drive], dl
    mov di, BOOTINFO
    mov cx, 128
    xor ax, ax
    rep stosw
    mov dword [BOOTINFO], 0x59455246
    movzx eax, dl
    mov [BOOTINFO+32], eax
    mov dword [BOOTINFO+36], KERNEL_SECTORS*512

; --- A20 -------------------------------------------------------------------
    mov ax, 0x2401
    int 0x15
    in  al, 0x92
    test al, 2
    jnz .a20done
    or  al, 2
    and al, 0xFE
    out 0x92, al
.a20done:

; --- E820 memory map -------------------------------------------------------
    xor ebx, ebx
    mov di, E820BUF
    xor bp, bp
.e820:
    mov eax, 0xE820
    mov edx, 0x534D4150
    mov ecx, 24
    mov dword [di+20], 1
    int 0x15
    jc  .e820done
    cmp eax, 0x534D4150
    jne .e820done
    inc bp
    add di, 24
    cmp bp, 64
    jae .e820done
    test ebx, ebx
    jnz .e820
.e820done:
    movzx eax, bp
    mov [BOOTINFO+24], eax
    mov dword [BOOTINFO+28], E820BUF

; --- load kernel into the bounce buffer ------------------------------------
.load:
    mov ax, [remaining]
    test ax, ax
    jz  .loaded
    cmp ax, 64
    jbe .cnt
    mov ax, 64
.cnt:
    mov [dap+2], ax
    mov si, dap
    mov ah, 0x42
    mov dl, [drive]
    int 0x13
    mov si, msg_disk
    jc  fail
    mov ax, [dap+2]
    sub [remaining], ax
    add word [dap+6], 0x800
    movzx eax, ax
    add [dap+8], eax
    jmp .load
.loaded:

; --- pick the best 32-bit linear framebuffer mode --------------------------
    mov dword [VBEINFO], 'VBE2'
    mov di, VBEINFO
    mov ax, 0x4F00
    int 0x10
    mov si, msg_vbe
    cmp ax, 0x004F
    jne fail
    lfs si, [VBEINFO+14]
.mode:
    mov cx, [fs:si]
    cmp cx, 0xFFFF
    je  .modes_done
    add si, 2
    push si
    push fs
    push cx
    mov di, MODEINFO
    mov ax, 0x4F01
    int 0x10
    pop cx
    pop fs
    pop si
    cmp ax, 0x004F
    jne .mode
    mov ax, [MODEINFO]
    and ax, 0x0091
    cmp ax, 0x0091
    jne .mode
    cmp byte [MODEINFO+25], 32
    jne .mode
    mov bx, prefs               ; rank = index in preference table
    xor dx, dx
.rank:
    cmp dx, [best_rank]
    jae .mode
    mov ax, [bx]
    cmp ax, [MODEINFO+18]
    jne .norank
    mov ax, [bx+2]
    cmp ax, [MODEINFO+20]
    je  .take
.norank:
    add bx, 4
    inc dx
    jmp .rank
.take:
    mov [best_rank], dx
    mov [best_mode], cx
    mov eax, [MODEINFO+40]
    mov [BOOTINFO+4], eax
    movzx eax, word [MODEINFO+18]
    mov [BOOTINFO+8], eax
    movzx eax, word [MODEINFO+20]
    mov [BOOTINFO+12], eax
    movzx eax, word [MODEINFO+16]
    mov [BOOTINFO+16], eax
    mov dword [BOOTINFO+20], 32
    jmp .mode
.modes_done:
    mov bx, [best_mode]
    mov si, msg_vbe
    test bx, bx
    jz  fail
    or  bx, 0x4000
    mov ax, 0x4F02
    int 0x10
    cmp ax, 0x004F
    mov si, msg_vbe
    jne fail

; --- protected mode --------------------------------------------------------
    cli
    lgdt [gdtr]
    mov eax, cr0
    or  al, 1
    mov cr0, eax
    jmp 0x08:pm32

fail:
    lodsb
    test al, al
    jz  .halt
    mov ah, 0x0E
    mov bx, 7
    int 0x10
    jmp fail
.halt:
    hlt
    jmp .halt

bits 32
pm32:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov esp, 0x7C00
    mov edi, 0x1000             ; identity map 4 GiB with 2 MiB pages
    xor eax, eax
    mov ecx, 0x6000/4
    rep stosd
    mov dword [0x1000], 0x2003
    mov dword [0x2000], 0x3003
    mov dword [0x2008], 0x4003
    mov dword [0x2010], 0x5003
    mov dword [0x2018], 0x6003
    mov edi, 0x3000
    mov eax, 0x83
    mov ecx, 2048
.pd:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .pd

    mov eax, cr4
    or  eax, (1<<5)|(1<<9)|(1<<10)   ; PAE, OSFXSR, OSXMMEXCPT
    mov cr4, eax
    mov eax, 0x1000
    mov cr3, eax
    mov ecx, 0xC0000080
    rdmsr
    or  eax, (1<<8)|(1<<11)          ; LME, NXE
    wrmsr
    mov eax, cr0
    and eax, ~(1<<2)                 ; EM off
    or  eax, (1<<31)|(1<<16)|(1<<1)  ; PG, WP, MP
    mov cr0, eax
    jmp 0x18:lm64

bits 64
lm64:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    xor eax, eax
    mov fs, ax
    mov gs, ax
    mov esi, 0x10000
    mov edi, 0x100000
    mov ecx, KERNEL_SECTORS*512/8
    rep movsq
    mov edi, BOOTINFO
    mov eax, 0x100000
    jmp rax

align 8
gdt:
    dq 0
    dq 0x00CF9A000000FFFF       ; 0x08 code32
    dq 0x00CF92000000FFFF       ; 0x10 data
    dq 0x00AF9A000000FFFF       ; 0x18 code64
gdtr:
    dw gdtr-gdt-1
    dd gdt

align 4
dap:       db 16, 0
           dw 0
           dw 0, 0x1000
           dq KERNEL_LBA
remaining  dw KERNEL_SECTORS
best_mode  dw 0
best_rank  dw 4
prefs      dw 1280,800, 1024,768, 1280,720, 800,600
drive      db 0
msg_disk   db "Reynard OS: kernel read error", 0
msg_vbe    db "Reynard OS: no 32-bit VESA mode", 0
