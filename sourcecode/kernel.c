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

    term_use_vga(false);               /* text mode is gone: serial only from now on */
    gfx_fill_direct(0x000000FF);       /* solid blue */

    halt_forever();
}