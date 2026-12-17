#include "idt.h"
#include "io.h"
#include "string.h"

typedef struct PACKED {
    uint16_t limit;
    uint64_t base;
} DescriptorPtr;

typedef struct PACKED {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} IdtEntry;

extern void gdt_flush(uint64_t ptr);
extern void idt_flush(uint64_t ptr);
extern uint64_t isr_stub_table[48];

static uint64_t g_gdt[3] ALIGNED(16) = {
    0x0000000000000000ULL, /* 0x00: Null */
    0x00AF9A000000FFFFULL, /* 0x08: 64-bit Kernel Code */
    0x00AF92000000FFFFULL  /* 0x10: 64-bit Kernel Data */
};

static IdtEntry g_idt[256] ALIGNED(16);
static IrqHandler g_irq_handlers[16];
static volatile uint64_t g_irq_counts[16];
static volatile uint64_t g_irq_total = 0;

static const char* const g_exc_names[32] = {
    "Divide-by-Zero", "Debug", "NMI", "Breakpoint",
    "Overflow", "Bound Range", "Invalid Opcode", "Device Not Available",
    "Double Fault", "Coprocessor Segment", "Invalid TSS", "Segment Not Present",
    "Stack-Segment Fault", "General Protection Fault", "Page Fault", "Reserved",
    "x87 FP Exception", "Alignment Check", "Machine Check", "SIMD FP Exception",
    "Virtualization", "Control Protection", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor Injection", "VMM Comm", "Security Exception", "Reserved"
};

static void idt_set_gate(uint8_t vec, uint64_t handler, uint8_t flags) {
    g_idt[vec].offset_low  = (uint16_t)(handler & 0xFFFF);
    g_idt[vec].selector    = 0x08;
    g_idt[vec].ist         = 0;
    g_idt[vec].type_attr   = flags;
    g_idt[vec].offset_mid  = (uint16_t)((handler >> 16) & 0xFFFF);
    g_idt[vec].offset_high = (uint32_t)((handler >> 32) & 0xFFFFFFFF);
    g_idt[vec].zero        = 0;
}

static void pic_remap(void) {
    /* ICW1: start init sequence in cascade mode */
    outb(0x20, 0x11); io_wait();
    outb(0xA0, 0x11); io_wait();
    /* ICW2: Master PIC vector offset 0x20 (32), Slave PIC offset 0x28 (40) */
    outb(0x21, 0x20); io_wait();
    outb(0xA1, 0x28); io_wait();
    /* ICW3: Master has slave at IRQ2 (0x04), Slave cascade identity 2 */
    outb(0x21, 0x04); io_wait();
    outb(0xA1, 0x02); io_wait();
    /* ICW4: 8086/88 mode */
    outb(0x21, 0x01); io_wait();
    outb(0xA1, 0x01); io_wait();

    /* Unmask IRQ0 (PIT), IRQ1 (KB), IRQ2 (Cascade), IRQ12 (PS/2 Mouse) */
    outb(0x21, 0xF8); /* Master: bits 0,1,2 unmasked (1111 1000) */
    outb(0xA1, 0xEF); /* Slave:  bit 4 (IRQ12) unmasked (1110 1111) */
}

static void pic_send_eoi(uint8_t irq) {
    if (irq >= 8) {
        outb(0xA0, 0x20);
    }
    outb(0x20, 0x20);
}

void gdt_idt_init(void) {
    DescriptorPtr gdt_ptr;
    gdt_ptr.limit = sizeof(g_gdt) - 1;
    gdt_ptr.base = (uint64_t)(uintptr_t)&g_gdt;
    gdt_flush((uint64_t)(uintptr_t)&gdt_ptr);

    memset(g_idt, 0, sizeof(g_idt));
    memset(g_irq_handlers, 0, sizeof(g_irq_handlers));
    for (int i = 0; i < 16; i++) g_irq_counts[i] = 0;

    for (uint8_t i = 0; i < 48; i++) {
        idt_set_gate(i, isr_stub_table[i], 0x8E); /* Present | Ring0 | 64-bit Interrupt Gate */
    }

    pic_remap();

    DescriptorPtr idt_ptr;
    idt_ptr.limit = sizeof(g_idt) - 1;
    idt_ptr.base = (uint64_t)(uintptr_t)&g_idt;
    idt_flush((uint64_t)(uintptr_t)&idt_ptr);

    serial_printf("[IDT] 64-bit GDT & 256-entry IDT loaded; Dual 8259A PIC remapped to 32..47\n");
}

void irq_register(uint8_t irq, IrqHandler handler) {
    if (irq < 16) {
        g_irq_handlers[irq] = handler;
    }
}

uint64_t irq_get_count(uint8_t irq) {
    return (irq < 16) ? g_irq_counts[irq] : 0;
}

uint64_t irq_get_total(void) {
    return g_irq_total;
}

void isr_dispatch(InterruptFrame* frame) {
    if (frame->int_no < 32) {
        serial_printf("\n!!! KERNEL PANIC: Exception %lu (%s) !!!\n",
                      (unsigned long)frame->int_no,
                      g_exc_names[frame->int_no]);
        serial_printf("RIP=0x%016lx ERR=0x%lx CR2=0x%016lx RSP=0x%016lx\n",
                      (unsigned long)frame->rip,
                      (unsigned long)frame->err_code,
                      (unsigned long)read_cr2(),
                      (unsigned long)frame->rsp);
        cli();
        for (;;) hlt();
    }

    if (frame->int_no >= 32 && frame->int_no < 48) {
        uint8_t irq = (uint8_t)(frame->int_no - 32);
        g_irq_counts[irq]++;
        g_irq_total++;
        if (g_irq_handlers[irq]) {
            g_irq_handlers[irq](frame);
        }
        pic_send_eoi(irq);
    }
}
