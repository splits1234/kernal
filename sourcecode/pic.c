#include "kernel.h"

#define PIC1_CMD  0x20
#define PIC1_DATA 0x21
#define PIC2_CMD  0xA0
#define PIC2_DATA 0xA1

void pic_remap(void) {
    outb(PIC1_CMD,  0x11); io_wait();   /* ICW1: start init, ICW4 will follow */
    outb(PIC2_CMD,  0x11); io_wait();
    outb(PIC1_DATA, 0x20); io_wait();   /* ICW2: master IRQs -> vectors 32..39 */
    outb(PIC2_DATA, 0x28); io_wait();   /*       slave  IRQs -> vectors 40..47 */
    outb(PIC1_DATA, 0x04); io_wait();   /* ICW3: slave hangs off master's IRQ2 */
    outb(PIC2_DATA, 0x02); io_wait();   /*       slave's cascade identity */
    outb(PIC1_DATA, 0x01); io_wait();   /* ICW4: 8086 mode */
    outb(PIC2_DATA, 0x01); io_wait();
    outb(PIC1_DATA, 0xFF);              /* mask ALL irqs; we unmask what we use */
    outb(PIC2_DATA, 0xFF);
}

void pic_unmask(uint8_t irq) {
    uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    if (irq >= 8) {
        irq -= 8;
        outb(PIC1_DATA, inb(PIC1_DATA) & ~(1 << 2));   /* slave needs IRQ2 open too */
    }
    outb(port, inb(port) & ~(1 << irq));
}