#ifndef KERNEL_H
#define KERNEL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* ---- more declarations get added below as we go ---- */
/* ---------- port I/O ---------- */
static inline void outb(uint16_t port, uint8_t v) {
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(port));
}
static inline uint8_t inb(uint16_t port) {
    uint8_t r;
    __asm__ volatile ("inb %1, %0" : "=a"(r) : "Nd"(port));
    return r;
}
static inline void io_wait(void) { outb(0x80, 0); }   /* tiny delay */

/* fast 32-bit block copy / fill (used by graphics later) */
static inline void memcpy32(void *d, const void *s, size_t n) {
    __asm__ volatile ("rep movsl" : "+D"(d), "+S"(s), "+c"(n) : : "memory");
}
static inline void memset32(void *d, uint32_t v, size_t n) {
    __asm__ volatile ("rep stosl" : "+D"(d), "+c"(n) : "a"(v) : "memory");
}

/* ---------- lib.c ---------- */
void  *memcpy(void *dst, const void *src, size_t n);
void  *memmove(void *dst, const void *src, size_t n);
void  *memset(void *dst, int c, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);

/* ---------- serial.c ---------- */
void serial_init(void);
void serial_write(char c);

/* ---------- term.c ---------- */
enum { C_BLACK, C_BLUE, C_GREEN, C_CYAN, C_RED, C_MAGENTA, C_BROWN, C_LGREY,
       C_DGREY, C_LBLUE, C_LGREEN, C_LCYAN, C_LRED, C_LMAGENTA, C_YELLOW, C_WHITE };
void term_clear(void);
void term_setcolor(uint8_t fg, uint8_t bg);
void term_use_vga(bool on);
void term_putchar(char c);
void print(const char *s);
void print_hex(uint32_t v);
void print_int(int32_t v);
void newline(void);
void backspace(void);

/* ---------- interrupts ---------- */
struct regs {
    uint32_t gs, fs, es, ds;                          /* pushed by isr_common */
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;  /* pushed by pusha */
    uint32_t int_no, err_code;                        /* pushed by the stub */
    uint32_t eip, cs, eflags;                         /* pushed by the CPU */
};
typedef void (*irq_handler_t)(struct regs *);

void gdt_init(void);
void idt_init(void);
void pic_remap(void);
void pic_unmask(uint8_t irq);
void irq_install(int vector, irq_handler_t h);

static inline __attribute__((noreturn)) void halt_forever(void) {
    for (;;) __asm__ volatile ("cli; hlt");
}

/* ---------- keyboard.c ---------- */
#define K_ESC   0x01
#define K_ENTER 0x1C
#define K_SPACE 0x39
#define K_W     0x11
#define K_A     0x1E
#define K_S     0x1F
#define K_D     0x20
#define K_UP    (0x80 + 0x48)
#define K_DOWN  (0x80 + 0x50)
#define K_LEFT  (0x80 + 0x4B)
#define K_RIGHT (0x80 + 0x4D)

extern volatile bool keys[256];     /* true while held */
void kb_init(void);
bool key_hit(uint8_t k);            /* true once per fresh key-down */

/* ---------- timer.c ---------- */
void     timer_init(uint32_t hz);
uint32_t timer_ticks(void);

/* ---------- multiboot info (from GRUB) ---------- */
struct mb_info {
    uint32_t flags;
    uint32_t mem_lower, mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count, mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length, mmap_addr;
    uint32_t drives_length, drives_addr;
    uint32_t config_table;
    uint32_t boot_loader_name;
    uint32_t apm_table;
    uint32_t vbe_control_info, vbe_mode_info;
    uint16_t vbe_mode, vbe_interface_seg, vbe_interface_off, vbe_interface_len;
    uint64_t fb_addr;
    uint32_t fb_pitch, fb_width, fb_height;
    uint8_t  fb_bpp, fb_type;       /* type 1 = direct RGB */
    uint8_t  color_info[6];
} __attribute__((packed));

_Static_assert(__builtin_offsetof(struct mb_info, fb_addr) == 88,  "mb_info layout is wrong");
_Static_assert(__builtin_offsetof(struct mb_info, fb_bpp)  == 108, "mb_info layout is wrong");

/* ---------- gfx.c ---------- */
bool gfx_init(struct mb_info *mbi);
int  gfx_w(void);
int  gfx_h(void);
void gfx_put_pixel(int x, int y, uint32_t color);
void gfx_fill_rect(int x, int y, int w, int h, uint32_t color);
void gfx_clear(uint32_t color);
void gfx_flip(void);
void gfx_draw_char(int x, int y, char ch, uint32_t color, int scale);
void gfx_draw_string(int x, int y, const char *s, uint32_t color, int scale);
void gfx_draw_int(int x, int y, int v, uint32_t color, int scale);

/* ---------- game.c ---------- */
void game_run(void);

#endif