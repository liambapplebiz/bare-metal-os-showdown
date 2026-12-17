; Luma BIOS loader. Keep the VBE descriptor and E820 table in low memory.
org 0x8000
bits 16
%define INFO  0x5000
%define MODE  0x5200
%define MAP   0x5400
%define COUNT 0x4ffc
%define SMAP  0x534d4150

stage2:
    cld
    mov [disk], dl
    mov al, 'L'
    out 0xe9, al
    in al, 0x92           ; fast A20
    or al, 2
    and al, 0xfe
    out 0x92, al

    xor ebx, ebx
    mov di, MAP
    mov dword [COUNT], 0
.memory:
    mov eax, 0xe820
    mov ecx, 24
    mov edx, SMAP
    mov dword [es:di+20], 1
    int 0x15
    jc .done
    cmp eax, SMAP
    jne .done
    cmp cx, 20
    jb .again
    test byte [es:di+20], 1
    jz .again
    inc dword [COUNT]
    add di, 24
    cmp di, MAP+24*128
    jae .done
.again:
    test ebx, ebx
    jnz .memory
.done:
    ; The bounce buffer begins at 1000:0000. Chunk reads never cross 64 KiB.
.load:
    mov eax, [left]
    test eax, eax
    jz video
    cmp eax, 127
    jbe .last
    mov eax, 127
.last:
    mov [length], ax
    mov byte [attempts], 3
.read:
    mov ax, [length]
    mov [packet+2], ax
    mov si, packet
    mov dl, [disk]
    mov ah, 0x42
    int 0x13
    jnc .copy
    mov dl, [disk]
    xor ah, ah
    int 0x13
    dec byte [attempts]
    jnz .read
    mov si, disk_error
    jmp fail
.copy:
    cli
    cld
    movzx ecx, word [length]
    add [packet+8], ecx
    sub [left], ecx
    shl ecx, 7
    mov esi, 0x10000
    mov edi, [dest]
    lgdt [gdtr]
    mov eax, cr0
    or al, 1
    mov cr0, eax
    jmp 0x18:.protected16
.protected16:
    mov ax, 0x10
    mov es, ax
    mov ds, ax
    a32 rep movsd
    mov ax, 0x20
    mov ds, ax
    mov es, ax
    mov eax, cr0
    and al, 0xfe
    mov cr0, eax
    jmp 0:.real
.real:
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov [dest], edi
    sti
    jmp .load

video:
    mov dword [INFO], 'VBE2'
    mov di, INFO
    mov ax, 0x4f00
    int 0x10
    cmp ax, 0x004f
    jne .error
    mov si, sizes
.priority:
    mov [choice], si
    les di, [INFO+14]
    mov [list], di
    mov [list+2], es
    mov word [guard], 1024
.scan:
    dec word [guard]
    jz .error
    les di, [list]
    mov cx, [es:di]
    add word [list], 2
    xor ax, ax
    mov es, ax
    cmp cx, 0xffff
    je .next
    mov [mode_id], cx
    mov di, MODE
    mov ax, 0x4f01
    int 0x10
    cmp ax, 0x004f
    jne .scan
    mov ax, [MODE]
    and ax, 0x91          ; supported, graphics, linear framebuffer
    cmp ax, 0x91
    jne .scan
    cmp byte [MODE+25], 32
    jne .scan
    cmp byte [MODE+27], 6 ; direct color
    jne .scan
    cmp dword [MODE+31], 0x08081008
    jne .scan
    cmp word [MODE+35], 8
    jne .scan
    mov si, [choice]
    mov eax, [si]
    cmp eax, [MODE+18]
    jne .scan
    mov bx, [mode_id]
    or bx, 0x4000
    mov ax, 0x4f02
    int 0x10
    cmp ax, 0x004f
    je launch
    jmp .scan
.next:
    mov si, [choice]
    add si, 4
    cmp word [si], 0
    jne .priority
.error:
    mov si, vbe_error
fail:
    lodsb
    test al, al
    jz .off
    out 0xe9, al
    mov ah, 0x0e
    mov bx, 7
    int 0x10
    jmp fail
.off:
    cli
    hlt
    jmp .off

launch:
    cli
    lgdt [gdtr]
    mov eax, cr0
    and eax, ~12         ; x87 enabled, TS clear
    or eax, 0x23         ; native math faults, MP, PE
    mov cr0, eax
    jmp 0x08:flat
bits 32
flat:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x9c000
    cld
    fninit
    mov eax, 0x100000
    jmp eax

align 8
gdt:
    dq 0
    dq 0x00cf9a000000ffff   ; flat code and data
    dq 0x00cf92000000ffff
    dq 0x00009a000000ffff   ; 16-bit transition descriptors
    dq 0x000092000000ffff
gdtr: dw gdtr-gdt-1
    dd gdt
align 4
packet:
    db 0x10, 0
    dw 0, 0, 0x1000
    dq 17
left dd KERNEL_SECTORS
dest dd 0x100000
length dw 0
disk db 0
attempts db 0
list dd 0
guard dw 0
choice dw 0
mode_id dw 0
sizes dw 1280,800, 1280,768, 1024,768, 0
disk_error db 'Luma: disk read failed',0
vbe_error db 'Luma: 32-bit standard VGA required',0
times 8192-($-$$) db 0
