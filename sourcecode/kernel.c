#include "kernel.h"

void kernel_main(uint32_t magic, struct mb_info *mbi) {
    serial_init();
    term_clear();

    if (magic != 0x2BADB002) {
        print("not booted by a multiboot loader!\n");
        halt_forever();
    }

    gdt_init();
    pic_remap();
    idt_init();
    kb_init();
    timer_init(60);

    if (!gfx_init(mbi)) {
        print("no usable 32bpp framebuffer\n");
        halt_forever();
    }

    term_use_vga(false);                 /* graphics mode: print goes to serial only */
    __asm__ volatile ("sti");

    game_run();                          /* never returns */
    halt_forever();
}