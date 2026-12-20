#include "kernel.h"

static uint8_t *fb;
static uint32_t pitch, width, height;

bool gfx_init(struct mb_info *mbi) {
    if (!(mbi->flags & (1 << 12))) return false;    /* no framebuffer info */
    if (mbi->fb_type != 1)         return false;    /* not direct RGB */
    if (mbi->fb_bpp != 32)         return false;
    fb     = (uint8_t *)(uint32_t)mbi->fb_addr;
    pitch  = mbi->fb_pitch;
    width  = mbi->fb_width;
    height = mbi->fb_height;
    return true;
}

void gfx_fill_direct(uint32_t color) {
    for (uint32_t y = 0; y < height; y++) {
        uint32_t *row = (uint32_t *)(fb + y * pitch);
        for (uint32_t x = 0; x < width; x++) row[x] = color;
    }
}