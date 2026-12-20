#include "kernel.h"
#include "font8x8_basic.h"      /* include in exactly ONE .c file */

#define MAXW 1280
#define MAXH 1024

static uint32_t backbuf[MAXW * MAXH];   /* lives in .bss, ~5 MB */
static uint8_t *fb;
static uint32_t fb_pitch, fb_w, fb_h;

bool gfx_init(struct mb_info *mbi) {
    if (!(mbi->flags & (1 << 12)))                 return false;
    if (mbi->fb_type != 1 || mbi->fb_bpp != 32)    return false;
    if (mbi->fb_width > MAXW || mbi->fb_height > MAXH) return false;
    fb       = (uint8_t *)(uint32_t)mbi->fb_addr;
    fb_pitch = mbi->fb_pitch;
    fb_w     = mbi->fb_width;
    fb_h     = mbi->fb_height;
    return true;
}

int gfx_w(void) { return (int)fb_w; }
int gfx_h(void) { return (int)fb_h; }

void gfx_put_pixel(int x, int y, uint32_t c) {
    if ((uint32_t)x >= fb_w || (uint32_t)y >= fb_h) return;    /* bounds check */
    backbuf[y * fb_w + x] = c;
}

void gfx_clear(uint32_t c) { memset32(backbuf, c, fb_w * fb_h); }

void gfx_fill_rect(int x, int y, int w, int h, uint32_t c) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w > (int)fb_w) ? (int)fb_w : x + w;
    int y1 = (y + h > (int)fb_h) ? (int)fb_h : y + h;
    if (x1 <= x0 || y1 <= y0) return;
    for (int j = y0; j < y1; j++)
        memset32(&backbuf[j * fb_w + x0], c, x1 - x0);
}

/* copy the finished frame to the screen (use pitch, not width*4!) */
void gfx_flip(void) {
    for (uint32_t y = 0; y < fb_h; y++)
        memcpy32(fb + y * fb_pitch, &backbuf[y * fb_w], fb_w);
}

void gfx_draw_char(int x, int y, char ch, uint32_t c, int s) {
    uint8_t idx = (uint8_t)ch;
    if (idx > 127) return;
    for (int row = 0; row < 8; row++) {
        uint8_t bits = (uint8_t)font8x8_basic[idx][row];
        for (int col = 0; col < 8; col++)
            if (bits & (1 << col))                 /* bit 0 = leftmost pixel */
                gfx_fill_rect(x + col * s, y + row * s, s, s, c);
    }
}

void gfx_draw_string(int x, int y, const char *str, uint32_t c, int s) {
    for (; *str; str++, x += 8 * s)
        gfx_draw_char(x, y, *str, c, s);
}

void gfx_draw_int(int x, int y, int v, uint32_t c, int s) {
    char buf[12];
    int i = 11;
    buf[i] = 0;
    uint32_t u = v < 0 ? -(uint32_t)v : (uint32_t)v;
    do { buf[--i] = '0' + (u % 10); u /= 10; } while (u);
    if (v < 0) buf[--i] = '-';
    gfx_draw_string(x, y, &buf[i], c, s);
}