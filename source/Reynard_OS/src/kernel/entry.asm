; Reynard OS - kernel entry, interrupt stubs.
bits 64
section .text.start
global _start
extern kmain, trap_dispatch, __bss_start, __bss_end
_start:
    mov rbx, rdi
    mov rdi, __bss_start
    mov rcx, __bss_end
    sub rcx, rdi
    shr rcx, 3
    xor eax, eax
    rep stosq
    mov rsp, boot_stack_top
    xor ebp, ebp
    mov rdi, rbx
    call kmain
.hang:
    cli
    hlt
    jmp .hang

section .text
; Every vector funnels into one path: full GPR + SSE state is saved on the
; interrupted thread's stack, trap_dispatch() returns the frame to resume.
%macro ISR 1
isr%1:
    %if !(%1 == 8 || (%1 >= 10 && %1 <= 14) || %1 == 17 || %1 == 21 || %1 == 29 || %1 == 30)
    push 0
    %endif
    push %1
    jmp isr_common
%endmacro
%assign i 0
%rep 64
ISR i
%assign i i+1
%endrep

isr_common:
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
    cld
    sub rsp, 512
    fxsave64 [rsp]
    mov rdi, rsp
    call trap_dispatch
    mov rsp, rax
    fxrstor64 [rsp]
    add rsp, 512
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
    add rsp, 16
    iretq

global load_tables
load_tables:                    ; rdi = gdtr, rsi = idtr
    lgdt [rdi]
    lidt [rsi]
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov ax, 0x18
    ltr ax
    pop rax
    push 0x08
    push rax
    retfq

section .rodata
global isr_table
isr_table:
%assign i 0
%rep 64
    dq isr%+i
%assign i i+1
%endrep

section .bss
align 16
    resb 65536
boot_stack_top:
