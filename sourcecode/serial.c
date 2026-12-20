#include "kernel.h"

#define COM1 0x3F8

void serial_init(void) {
    outb(COM1 + 1, 0x00);   /* disable serial interrupts */
    outb(COM1 + 3, 0x80);   /* DLAB on: lets us set the baud divisor */
    outb(COM1 + 0, 0x03);   /* divisor = 3 (38400 baud) */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);   /* 8 bits, no parity, 1 stop bit */
    outb(COM1 + 2, 0xC7);   /* enable + clear FIFO */
    outb(COM1 + 4, 0x0B);
}

void serial_write(char c) {
    if (c == '\n') serial_write('\r');
    while (!(inb(COM1 + 5) & 0x20)) { }   /* wait until transmit buffer is empty */
    outb(COM1, (uint8_t)c);
}