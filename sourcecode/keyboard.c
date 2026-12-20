#include "kernel.h"

#define KB_DEBUG 0      /* set to 0 once you've seen it work */

volatile bool keys[256];
static volatile bool pressed[256];
static bool extended;

static void kb_handler(struct regs *r) {
    (void)r;
    uint8_t sc = inb(0x60);          /* ALWAYS read it, even for keys you ignore */

    if (sc == 0xE0) { extended = true; return; }

    bool release = sc & 0x80;
    uint8_t idx = (sc & 0x7F) + (extended ? 0x80 : 0);
    extended = false;

    if (release) {
        keys[idx] = false;
    } else {
        if (!keys[idx]) pressed[idx] = true;   /* ignore auto-repeat */
        keys[idx] = true;
    }

#if KB_DEBUG
    print(release ? "up   " : "down ");
    print_hex(idx);
    newline();
#endif
}

bool key_hit(uint8_t k) {
    bool p = pressed[k];
    pressed[k] = false;
    return p;
}

void kb_init(void) {
    irq_install(33, kb_handler);
    pic_unmask(1);
}