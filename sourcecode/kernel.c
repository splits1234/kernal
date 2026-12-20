#include "kernel.h"

void kernel_main(uint32_t magic, uint32_t mbi) {
    (void)magic;
    (void)mbi;

    volatile uint16_t *vga = (volatile uint16_t *)0xB8000;
    const char *msg = "Hello from my OS!";

    for (int i = 0; msg[i]; i++)
        vga[i] = (uint16_t)msg[i] | (0x0F << 8);   /* white on black */

    for (;;) __asm__ volatile ("cli; hlt");
}