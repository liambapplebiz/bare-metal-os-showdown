; 32-bit, ring 0 only. The boot GDT's flat data selectors remain loaded.
bits 32
section .text
extern hw_dispatch

%macro entry 1
int_%1:
    ; Normalize the CPU's exception frames to [vector, error, EIP, CS, EFLAGS].
%if %1 != 8 && (%1 < 10 || %1 > 14) && %1 != 17 && %1 != 21 && %1 != 29 && %1 != 30
    push dword 0
%endif
    push dword %1
    jmp interrupt_common
%endmacro

%assign vector 0
%rep 256
    entry vector
%assign vector vector+1
%endrep

interrupt_common:
    pushad
    cld
    mov ebx, esp                  ; preserved by the C ABI
    and esp, -16
    sub esp, 4
    push dword [ebx+40]           ; EIP
    push dword [ebx+36]           ; error
    push dword [ebx+32]           ; vector
    call hw_dispatch
    mov esp, ebx
    popad
    add esp, 8
    iretd

section .rodata align=4
global hw_vectors
hw_vectors:
%assign vector 0
%rep 256
    dd int_%+vector
%assign vector vector+1
%endrep

section .note.GNU-stack noalloc noexec nowrite progbits
