; =============================================================================
; NeonOS x86_64 - Stage 2 Bootloader
; Loaded at 0x0000:0x7E00 (max 8 sectors = 4096 bytes)
; Responsibilities:
;   1. Query BIOS E820 physical memory map -> BootInfo (0x5000)
;   2. Load 64-bit Kernel binary from LBA 9.. into 0x10000.. (real mode)
;   3. Enumerate VESA VBE 2.0/3.0 modes and activate 1024x768x32 LFB
;   4. Enable A20, enter 32-bit Protected Mode, relocate kernel to 0x100000
;   5. Build 4-level 64-bit Identity Page Tables (0..4 GiB via 2 MiB pages)
;   6. Enter 64-bit Long Mode and jump to kmain(BootInfo* = 0x5000) at 0x100000
; =============================================================================

[BITS 16]
[ORG 0x7E00]

%include "boot_config.inc"

BOOT_INFO_ADDR   equ 0x5000
E820_BUF_ADDR    equ 0x5100
VBE_INFO_ADDR    equ 0x6000
VBE_MODE_ADDR    equ 0x6200
KERNEL_STAGE_SEG equ 0x1000      ; 0x10000 physical staging address
KERNEL_FINAL_ADR equ 0x00100000  ; 1 MiB final kernel load address
PML4_ADDR        equ 0x70000     ; 24 KB page tables: 0x70000..0x75FFF

stage2_entry:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov [s2_boot_drive], dl

    ; Clear BootInfo page (0x5000..0x5FFF)
    mov di, BOOT_INFO_ADDR
    mov cx, 2048
    xor ax, ax
    rep stosw

    ; Populate BootInfo header
    mov dword [BOOT_INFO_ADDR + 0x00], 0x4E454F4E  ; Magic "NEON"
    mov dword [BOOT_INFO_ADDR + 0x20], KERNEL_SIZE_BYTES
    mov dword [BOOT_INFO_ADDR + 0x24], 0
    movzx eax, byte [s2_boot_drive]
    mov dword [BOOT_INFO_ADDR + 0x2C], eax

    ; 1. Query E820 physical memory map
    call detect_e820

    ; 2. Load kernel binary from disk (LBA 9..) into 0x10000..
    call load_kernel

    ; 3. Setup VESA VBE 1024x768x32 Linear Framebuffer
    call setup_vbe

    ; 4. Enable A20 gate
    call enable_a20

    ; 5. Enter 32-bit Protected Mode
    cli
    lgdt [gdt32_desc]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:pm32_entry

; -----------------------------------------------------------------------------
; detect_e820: Queries BIOS INT 15h E820 and stores up to 64 entries at 0x5100
; -----------------------------------------------------------------------------
detect_e820:
    xor ebx, ebx
    mov di, E820_BUF_ADDR
    xor bp, bp                  ; Entry counter
.next_entry:
    mov eax, 0xE820
    mov ecx, 24
    mov edx, 0x534D4150         ; 'SMAP'
    mov dword [es:di + 20], 1   ; ACPI 3.0 extended attrs default
    int 0x15
    jc .done
    cmp eax, 0x534D4150
    jne .done
    test ecx, ecx
    jz .skip
    ; Ignore zero-length regions
    mov eax, [es:di + 8]
    or eax, [es:di + 12]
    jz .skip
    add di, 24
    inc bp
    cmp bp, 64
    jae .done
.skip:
    test ebx, ebx
    jnz .next_entry
.done:
    movzx eax, bp
    mov dword [BOOT_INFO_ADDR + 0x14], eax
    ret

; -----------------------------------------------------------------------------
; load_kernel: Reads KERNEL_SECTORS from LBA 9 into 0x1000:0x0000 in 16-sec chunks
; -----------------------------------------------------------------------------
load_kernel:
    mov word [k_rem_sectors], KERNEL_SECTORS
    mov dword [k_cur_lba], 9
    mov word [k_cur_seg], KERNEL_STAGE_SEG

.load_loop:
    mov ax, [k_rem_sectors]
    test ax, ax
    jz .load_done

    ; Chunk size = min(remaining, 16 sectors = 8 KB)
    cmp ax, 16
    jbe .chunk_ok
    mov ax, 16
.chunk_ok:
    mov [k_chunk], ax

    ; Fill DAP
    mov [dap_k_count], ax
    mov word [dap_k_off], 0
    mov bx, [k_cur_seg]
    mov [dap_k_seg], bx
    mov eax, [k_cur_lba]
    mov [dap_k_lba_lo], eax
    mov dword [dap_k_lba_hi], 0

    ; INT 13h Extended Read
    mov si, dap_kernel
    mov ah, 0x42
    mov dl, [s2_boot_drive]
    int 0x13
    jc s2_disk_err

    ; Advance remaining, LBA, and destination segment
    mov ax, [k_chunk]
    sub [k_rem_sectors], ax
    movzx eax, ax
    add [k_cur_lba], eax
    shl ax, 5                   ; sectors * 512 / 16 = sectors * 32 paragraphs
    add [k_cur_seg], ax
    jmp .load_loop

.load_done:
    ret

s2_disk_err:
    mov si, msg_kerr
    call print_str16
    cli
    hlt
    jmp $

; -----------------------------------------------------------------------------
; setup_vbe: Finds 1024x768x32 LFB mode (fallback 800x600x32) and sets it
; -----------------------------------------------------------------------------
setup_vbe:
    ; Clear VBE info buffers (0x6000..0x63FF)
    mov di, VBE_INFO_ADDR
    mov cx, 512
    xor ax, ax
    rep stosw

    ; Set VBE2 signature
    mov dword [VBE_INFO_ADDR], 0x32454256 ; "VBE2"
    mov ax, 0x4F00
    mov di, VBE_INFO_ADDR
    int 0x10
    cmp ax, 0x004F
    jne vbe_err

    ; Initialize best mode tracking
    mov word [vbe_best_mode], 0

    ; VideoModePtr at VBE_INFO_ADDR + 14 (offset, segment)
    mov si, [VBE_INFO_ADDR + 14]
    mov ax, [VBE_INFO_ADDR + 16]
    mov fs, ax

.mode_loop:
    mov cx, [fs:si]
    cmp cx, 0xFFFF
    je .search_done
    add si, 2

    push fs
    push si
    push cx

    ; Query ModeInfoBlock
    mov ax, 0x4F01
    mov di, VBE_MODE_ADDR
    int 0x10

    pop cx
    pop si
    pop fs

    cmp ax, 0x004F
    jne .mode_loop

    ; Check attributes: bit 0 (supported) | bit 4 (graphics) | bit 7 (LFB) = 0x91
    mov ax, [VBE_MODE_ADDR + 0x00]
    and ax, 0x0091
    cmp ax, 0x0091
    jne .mode_loop

    ; Must be 32-bit Direct Color (MemoryModel == 6)
    cmp byte [VBE_MODE_ADDR + 0x19], 32
    jne .mode_loop
    cmp byte [VBE_MODE_ADDR + 0x1B], 6
    jne .mode_loop

    ; Prefer exact 1024x768
    cmp word [VBE_MODE_ADDR + 0x12], 1024
    jne .check_800
    cmp word [VBE_MODE_ADDR + 0x14], 768
    jne .mode_loop

    ; Exact 1024x768x32 found! Save immediately and finish
    call save_vbe_mode_info
    jmp .activate_vbe

.check_800:
    ; Keep 800x600x32 as fallback if no mode saved yet
    cmp word [vbe_best_mode], 0
    jne .mode_loop
    cmp word [VBE_MODE_ADDR + 0x12], 800
    jne .mode_loop
    cmp word [VBE_MODE_ADDR + 0x14], 600
    jne .mode_loop
    call save_vbe_mode_info
    jmp .mode_loop

.search_done:
    cmp word [vbe_best_mode], 0
    je vbe_err

.activate_vbe:
    mov ax, 0x4F02
    mov bx, [vbe_best_mode]
    or bx, 0x4000               ; Linear Framebuffer bit
    int 0x10
    cmp ax, 0x004F
    jne vbe_err
    ret

save_vbe_mode_info:
    mov [vbe_best_mode], cx
    movzx eax, word [VBE_MODE_ADDR + 0x12]
    mov [BOOT_INFO_ADDR + 0x04], eax     ; fb_width
    movzx eax, word [VBE_MODE_ADDR + 0x14]
    mov [BOOT_INFO_ADDR + 0x08], eax     ; fb_height
    movzx eax, word [VBE_MODE_ADDR + 0x10]
    mov [BOOT_INFO_ADDR + 0x0C], eax     ; fb_pitch
    movzx eax, byte [VBE_MODE_ADDR + 0x19]
    mov [BOOT_INFO_ADDR + 0x10], eax     ; fb_bpp
    mov eax, [VBE_MODE_ADDR + 0x28]
    mov [BOOT_INFO_ADDR + 0x18], eax     ; fb_addr low
    mov dword [BOOT_INFO_ADDR + 0x1C], 0 ; fb_addr high
    movzx eax, cx
    mov [BOOT_INFO_ADDR + 0x28], eax     ; vbe_mode
    ret

vbe_err:
    mov si, msg_vbe_err
    call print_str16
    cli
    hlt
    jmp $

; -----------------------------------------------------------------------------
; enable_a20: Fast A20 gate via port 0x92
; -----------------------------------------------------------------------------
enable_a20:
    in al, 0x92
    test al, 2
    jnz .done
    or al, 2
    and al, 0xFE
    out 0x92, al
.done:
    ret

print_str16:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bh, 0
    mov bl, 0x0E
    int 0x10
    jmp print_str16
.done:
    ret

; =============================================================================
; 32-bit Protected Mode: Relocate kernel & initialize 64-bit paging
; =============================================================================
[BITS 32]
pm32_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x00090000

    ; Relocate kernel from 0x10000 -> 0x100000 (1 MiB)
    mov esi, 0x00010000
    mov edi, KERNEL_FINAL_ADR
    mov ecx, (KERNEL_SIZE_BYTES + 3) / 4
    cld
    rep movsd

    ; Zero 24 KB page tables at 0x70000..0x75FFF
    mov edi, PML4_ADDR
    xor eax, eax
    mov ecx, (6 * 4096) / 4
    rep stosd

    ; PML4[0] -> PDPT at 0x71000 (Present | RW)
    mov dword [PML4_ADDR + 0], 0x71003

    ; PDPT[0..3] -> PD0..PD3 at 0x72000..0x75000 (maps full 0..4 GiB)
    mov dword [0x71000 + 0],  0x72003
    mov dword [0x71000 + 8],  0x73003
    mov dword [0x71000 + 16], 0x74003
    mov dword [0x71000 + 24], 0x75003

    ; Fill 2048 2MiB huge-page entries across PD0..PD3 (4 GiB identity map)
    mov edi, 0x72000
    mov eax, 0x00000083         ; Base 0x00000000 | Present | RW | PS(2MB)
    mov ecx, 2048
.fill_pd:
    mov dword [edi], eax
    mov dword [edi + 4], 0
    add eax, 0x00200000         ; +2 MiB
    add edi, 8
    loop .fill_pd

    ; Load CR3 with PML4
    mov eax, PML4_ADDR
    mov cr3, eax

    ; Enable PAE (CR4.PAE = bit 5)
    mov eax, cr4
    or eax, (1 << 5)
    mov cr4, eax

    ; Enable Long Mode in IA32_EFER MSR (0xC0000080, LME = bit 8)
    mov ecx, 0xC0000080
    rdmsr
    or eax, (1 << 8)
    wrmsr

    ; Enable Paging (CR0.PG = bit 31) and Protection (CR0.PE = bit 0)
    mov eax, cr0
    or eax, (1 << 31) | 1
    mov cr0, eax

    ; Load 64-bit GDT and far-jump to 64-bit trampoline
    lgdt [gdt64_desc]
    jmp 0x08:lm64_entry

; =============================================================================
; 64-bit Long Mode Trampoline -> Jump to Kernel at 0x100000
; =============================================================================
[BITS 64]
lm64_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Pass BootInfo* in RDI (System V AMD64 ABI arg 1)
    mov rdi, BOOT_INFO_ADDR
    mov rax, KERNEL_FINAL_ADR
    jmp rax

; =============================================================================
; Data & GDT Tables
; =============================================================================
[BITS 16]
s2_boot_drive: db 0
k_rem_sectors: dw 0
k_cur_lba:     dd 0
k_cur_seg:     dw 0
k_chunk:       dw 0
vbe_best_mode: dw 0

msg_kerr:      db "NeonOS Stage2: Kernel read failed!", 0
msg_vbe_err:   db "NeonOS Stage2: VBE 32-bit LFB not found!", 0

align 4
dap_kernel:
    db 0x10
    db 0x00
dap_k_count:  dw 0
dap_k_off:    dw 0
dap_k_seg:    dw 0
dap_k_lba_lo: dd 0
dap_k_lba_hi: dd 0

align 8
gdt32:
    dq 0x0000000000000000       ; Null
    dq 0x00CF9A000000FFFF       ; 32-bit Code
    dq 0x00CF92000000FFFF       ; 32-bit Data
gdt32_desc:
    dw gdt32_desc - gdt32 - 1
    dd gdt32

align 8
gdt64:
    dq 0x0000000000000000       ; Null
    dq 0x00AF9A000000FFFF       ; 64-bit Code (L=1, D=0)
    dq 0x00AF92000000FFFF       ; 64-bit Data
gdt64_desc:
    dw gdt64_desc - gdt64 - 1
    dd gdt64

; Pad Stage 2 to exactly 8 sectors (4096 bytes)
times 4096 - ($ - $$) db 0
