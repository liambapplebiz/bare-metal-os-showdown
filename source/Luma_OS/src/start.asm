bits 32
section .start progbits alloc exec nowrite align=16
global _start
extern __bss, __end, kmain
_start:
    mov al, 'K'
    out 0xe9, al
    mov edi, __bss
    mov ecx, __end
    sub ecx, edi
    shr ecx, 2
    xor eax, eax
    rep stosd
    xor ebp, ebp
    call kmain
.halt:
    cli
    hlt
    jmp .halt

section .note.GNU-stack noalloc noexec nowrite progbits
