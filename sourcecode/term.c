#include "kernel.h"

#define VGA_W 80
#define VGA_H 25

static volatile uint16_t *const VGA = (volatile uint16_t *)0xB8000;
static int cx, cy;
static uint8_t color = (C_BLACK << 4) | C_WHITE;
static bool vga_on = true;

static uint16_t cell(char c) {
    return (uint16_t)(uint8_t)c | ((uint16_t)color << 8);
}

static void update_cursor(void) {
    uint16_t pos = cy * VGA_W + cx;
    outb(0x3D4, 0x0F); outb(0x3D5, pos & 0xFF);
    outb(0x3D4, 0x0E); outb(0x3D5, (pos >> 8) & 0xFF);
}

void term_setcolor(uint8_t fg, uint8_t bg) { color = (bg << 4) | fg; }
void term_use_vga(bool on) { vga_on = on; }

void term_clear(void) {
    for (int i = 0; i < VGA_W * VGA_H; i++) VGA[i] = cell(' ');
    cx = cy = 0;
    update_cursor();
}

static void scroll(void) {
    for (int y = 1; y < VGA_H; y++)
        for (int x = 0; x < VGA_W; x++)
            VGA[(y - 1) * VGA_W + x] = VGA[y * VGA_W + x];
    for (int x = 0; x < VGA_W; x++)
        VGA[(VGA_H - 1) * VGA_W + x] = cell(' ');
    cy = VGA_H - 1;
}

void term_putchar(char c) {
    serial_write(c);
    if (!vga_on) return;            /* graphics mode: serial only */

    if (c == '\n') { cx = 0; cy++; }
    else if (c == '\b') {
        if (cx > 0) { cx--; VGA[cy * VGA_W + cx] = cell(' '); }
    } else {
        VGA[cy * VGA_W + cx] = cell(c);
        cx++;
    }
    if (cx >= VGA_W) { cx = 0; cy++; }
    if (cy >= VGA_H) scroll();
    update_cursor();
}

void print(const char *s) { while (*s) term_putchar(*s++); }
void newline(void)         { term_putchar('\n'); }
void backspace(void)       { term_putchar('\b'); }

void print_hex(uint32_t v) {
    print("0x");
    for (int i = 28; i >= 0; i -= 4)
        term_putchar("0123456789ABCDEF"[(v >> i) & 0xF]);
}

void print_int(int32_t v) {
    char buf[12];
    int i = 11;
    buf[i] = 0;
    uint32_t u = v < 0 ? -(uint32_t)v : (uint32_t)v;
    do { buf[--i] = '0' + (u % 10); u /= 10; } while (u);
    if (v < 0) buf[--i] = '-';
    print(&buf[i]);
}