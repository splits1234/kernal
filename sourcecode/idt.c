#include "kernel.h"

struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;      /* 0x08 = our code segment */
    uint8_t  zero;
    uint8_t  type_attr;     /* 0x8E = present, ring 0, 32-bit interrupt gate */
    uint16_t offset_high;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_ptr   ip;
static irq_handler_t    handlers[48];

extern uint32_t isr_stub_table[48];      /* built in isr.s */

static const char *exc_name[32] = {
    "Divide error", "Debug", "NMI", "Breakpoint", "Overflow", "Bound range exceeded",
    "Invalid opcode", "Device not available", "Double fault", "Coprocessor overrun",
    "Invalid TSS", "Segment not present", "Stack fault", "General protection fault",
    "Page fault", "Reserved", "x87 FPU error", "Alignment check", "Machine check",
    "SIMD FP exception", "Virtualization", "Control protection",
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor injection", "VMM communication", "Security", "Reserved"
};

static void idt_set_gate(int n, uint32_t handler) {
    idt[n].offset_low  = handler & 0xFFFF;
    idt[n].selector    = 0x08;
    idt[n].zero        = 0;
    idt[n].type_attr   = 0x8E;
    idt[n].offset_high = (handler >> 16) & 0xFFFF;
}

void irq_install(int vector, irq_handler_t h) { handlers[vector] = h; }

void idt_init(void) {
    ip.limit = sizeof(idt) - 1;
    ip.base  = (uint32_t)&idt;
    memset(idt, 0, sizeof(idt));
    for (int i = 0; i < 48; i++) idt_set_gate(i, isr_stub_table[i]);
    __asm__ volatile ("lidt %0" : : "m"(ip));
}

/* called from isr_common in isr.s */
void isr_handler(struct regs *r) {
    uint32_t n = r->int_no;

    if (n < 32) {                                   /* CPU exception */
        print("\nEXCEPTION "); print_int(n); print(": ");
        print(exc_name[n] ? exc_name[n] : "Unknown");
        print("\n  err="); print_hex(r->err_code);
        print("  eip=");     print_hex(r->eip);
        newline();
        if (n == 3) return;                         /* breakpoint: carry on */
        halt_forever();                             /* everything else is fatal for now */
    }

    if (n >= 40) outb(0xA0, 0x20);                  /* EOI to slave first if IRQ >= 8 */
    outb(0x20, 0x20);                               /* EOI to master */
    if (handlers[n]) handlers[n](r);
}