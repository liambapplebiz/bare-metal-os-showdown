#ifndef NEON_IDT_H
#define NEON_IDT_H

#include "types.h"

typedef void (*IrqHandler)(InterruptFrame* frame);

void     gdt_idt_init(void);
void     irq_register(uint8_t irq, IrqHandler handler);
uint64_t irq_get_count(uint8_t irq);
uint64_t irq_get_total(void);

#endif
