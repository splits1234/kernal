#include "kernel.h"

static volatile uint32_t ticks;

static void timer_handler(struct regs *r) {
    (void)r;
    ticks++;                         /* that's it. No drawing in here. */
}

void timer_init(uint32_t hz) {
    uint32_t div = 1193182 / hz;
    outb(0x43, 0x36);
    outb(0x40, div & 0xFF);
    outb(0x40, (div >> 8) & 0xFF);
    irq_install(32, timer_handler);
    pic_unmask(0);
}

uint32_t timer_ticks(void) { return ticks; }