#include "kernel.h"

void kernel_main(uint32_t magic, struct mb_info *mbi) {
    serial_init();
    term_clear();

    if (magic != 0x2BADB002) {
        print("not booted by a multiboot loader!\n");
        halt_forever();
    }

    if (!gfx_init(mbi)) {
        print("no usable 32bpp framebuffer. flags=");
        print_hex(mbi->flags);
        newline();
        halt_forever();
    }

    print("framebuffer: ");
    print_int(mbi->fb_width);  print("x");
    print_int(mbi->fb_height); print("x");
    print_int(mbi->fb_bpp);    print(" pitch=");
    print_int(mbi->fb_pitch);  newline();

    gdt_init(); pic_remap(); idt_init();
    kb_init();
    timer_init(60);
    term_use_vga(false);               /* text mode is gone: serial only from now on */
    __asm__ volatile ("sti");

    int x = 0;
    uint32_t last = 0;
    for (;;) {
        __asm__ volatile ("hlt");
        uint32_t t = timer_ticks();
        if (t == last) continue;       /* another interrupt woke us, not the timer */
        last = t;

        x = (x + 4) % ((int)gfx_w() + 100);
        gfx_clear(0x00101030);
        gfx_fill_rect(x - 100, (int)gfx_h() / 2 - 25, 100, 50, 0x00FF8800);
        gfx_draw_string(10, 10, "SCORE ", 0x00FFFFFF, 2);
        gfx_draw_int(10 + 6 * 16, 10, (int)t, 0x00FFFFFF, 2);
        gfx_flip();
    }
}