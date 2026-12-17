; =============================================================================
; NeonOS x86_64 - Kernel Entry Point, GDT/IDT Loaders, and 64-bit ISR/IRQ Stubs
; =============================================================================

[BITS 64]

extern kmain
extern isr_dispatch
extern _bss_start
extern _bss_end

global _start
global gdt_flush
global idt_flush
global isr_stub_table

section .text.entry
_start:
    cli
    ; Preserve BootInfo* (RDI) in RBX while clearing BSS
    mov rbx, rdi

    ; Zero BSS (Note: stack is inside .bss, so set RSP AFTER zeroing BSS!)
    mov rdi, _bss_start
    mov rcx, _bss_end
    sub rcx, rdi
    xor rax, rax
    cld
    rep stosb

    ; Set up 64 KB aligned kernel stack
    mov rsp, kernel_stack_top
    and rsp, ~0xF

    ; Call C entry: kmain(BootInfo* boot_info)
    mov rdi, rbx
    call kmain

.halt_forever:
    cli
    hlt
    jmp .halt_forever

section .text

; void gdt_flush(uint64_t gdt_ptr_addr)
gdt_flush:
    lgdt [rdi]
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    ; Far return to reload CS = 0x08
    pop rdi
    push 0x08
    push rdi
    retfq

; void idt_flush(uint64_t idt_ptr_addr)
idt_flush:
    lidt [rdi]
    ret

; Common 64-bit ISR/IRQ handler trampoline
; Stack on entry: [int_no], [err_code], [rip], [cs], [rflags], [rsp], [ss]
isr_common_stub:
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    ; Align RSP to 16 bytes for System V AMD64 ABI before calling C
    mov rdi, rsp            ; InterruptFrame* arg 1
    mov rbp, rsp
    and rsp, ~0xF
    call isr_dispatch
    mov rsp, rbp

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax

    add rsp, 16             ; Pop int_no and err_code
    iretq

%macro ISR_NOERR 1
isr_stub_%1:
    push 0                  ; Dummy error code
    push %1                 ; Interrupt vector
    jmp isr_common_stub
%endmacro

%macro ISR_ERR 1
isr_stub_%1:
    push %1                 ; Interrupt vector (CPU already pushed err_code)
    jmp isr_common_stub
%endmacro

; CPU Exceptions 0..31
ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31

; Remapped PIC IRQs 0..15 -> Vectors 32..47
ISR_NOERR 32
ISR_NOERR 33
ISR_NOERR 34
ISR_NOERR 35
ISR_NOERR 36
ISR_NOERR 37
ISR_NOERR 38
ISR_NOERR 39
ISR_NOERR 40
ISR_NOERR 41
ISR_NOERR 42
ISR_NOERR 43
ISR_NOERR 44
ISR_NOERR 45
ISR_NOERR 46
ISR_NOERR 47

section .rodata
align 8
isr_stub_table:
%assign i 0
%rep 48
    dq isr_stub_%+i
%assign i i+1
%endrep

section .bss
align 16
kernel_stack_bottom:
    resb 65536
kernel_stack_top:
