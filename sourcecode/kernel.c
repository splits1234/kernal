#include "kernel.h"

void kernel_main(uint32_t magic, uint32_t mbi) {
    (void)magic;
    (void)mbi;

    serial_init();
    term_clear();

    print("GDT... "); gdt_init();   print("ok\n");
    print("PIC... "); pic_remap();  print("ok\n");
    print("IDT... "); idt_init();   print("ok\n");

    kb_init();                                  /* install IRQ1 handler + unmask it */
    timer_init(60);
    __asm__ volatile ("sti");

    uint32_t last = 0;
    for (;;) {
        __asm__ volatile ("hlt");
        uint32_t t = timer_ticks();
        if (t != last && t % 60 == 0) {
            last = t;
            print_int(t / 60);
            print(" sec\n");
        }
    }  
}