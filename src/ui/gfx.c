// SPDX-License-Identifier: GPL-3.0-or-later
// 1080p software renderer, two buffers, modelled on the OpenOrbis font sample.
#include <proto-include.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#include <orbis/VideoOut.h>
#include "gfx.h"

#define W 1920
#define H 1080
static int video, back;
static int64_t frame;
static uint32_t *buf[2], *canvas; // draw in cached memory, then copy
static FT_Library ft;
static FT_Face face;

int gfx_init(void) {
    const size_t size = 0x1000000 + 0x200000, one = 0x900000;
    off_t phys;
    void *mem = NULL;
    OrbisVideoOutBufferAttribute attr;
    if (sceSysmoduleLoadModule(ORBIS_SYSMODULE_FREETYPE_OL) < 0 || FT_Init_FreeType(&ft) ||
        FT_New_Face(ft, "/app0/assets/fonts/font.ttf", 0, &face))
        return -1;
    video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
    if (video < 0 ||
        sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), size, 0x200000, 3, &phys) < 0 ||
        sceKernelMapDirectMemory(&mem, size, 0x33, 0, phys, 0x200000) < 0)
        return -1;
    buf[0] = mem;
    buf[1] = (uint32_t *)((char *)mem + one);
    off_t cphys;
    void *cmem = NULL; // memory type 0: write-back, fast to read while blending
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), 0x800000, 0x200000, 0, &cphys) < 0 ||
        sceKernelMapDirectMemory(&cmem, 0x800000, 0x33, 0, cphys, 0x200000) < 0)
        return -1;
    canvas = cmem;
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, W, H, W);
    if (sceVideoOutRegisterBuffers(video, 0, (void **)buf, 2, &attr) != 0) return -1;
    sceVideoOutSetFlipRate(video, 0);
    return 0;
}

static void pixel(int x, int y, uint32_t c) {
    if (x >= 0 && y >= 0 && x < W && y < H) canvas[y * W + x] = 0x80000000u | c;
}

void gfx_rect(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) pixel(i, j, c);
}

void gfx_card(int x, int y, int w, int h, int r, uint32_t c) {
    for (int j = 0; j < h; j++) {
        int dy = j < r ? r - j : j >= h - r ? j - (h - r - 1) : 0, in = 0;
        while (dy && (r - in) * (r - in) + dy * dy > r * r) in++;
        gfx_rect(x + in, y + j, w - 2 * in, 1, c);
    }
}

static uint32_t next_cp(const unsigned char **p) {
    uint32_t c = *(*p)++;
    int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (n) c &= 0x3F >> n;
    while (n-- && (**p & 0xC0) == 0x80) c = c << 6 | (*(*p)++ & 0x3F);
    return c;
}

void gfx_text(int x, int y, int size, uint32_t c, const char *text) {
    FT_Set_Pixel_Sizes(face, 0, size);
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        if (FT_Load_Char(face, next_cp(&p), FT_LOAD_RENDER)) continue;
        FT_GlyphSlot g = face->glyph;
        for (int j = 0; j < (int)g->bitmap.rows; j++)
            for (int i = 0; i < (int)g->bitmap.width; i++) {
                uint32_t a = g->bitmap.buffer[j * g->bitmap.pitch + i];
                int px = x + g->bitmap_left + i, py = y - g->bitmap_top + j;
                if (!a || px < 0 || py < 0 || px >= W || py >= H) continue;
                uint32_t bg = canvas[py * W + px], out = 0;
                for (int s = 0; s < 24; s += 8)
                    out |= ((((c >> s) & 255) * a + ((bg >> s) & 255) * (255 - a)) / 255) << s;
                pixel(px, py, out);
            }
        x += g->advance.x >> 6;
    }
}

void gfx_present(void) {
    OrbisVideoOutFlipStatus st;
    memcpy(buf[back], canvas, (size_t)W * H * 4);
    // A rejected flip leaves this buffer as the back buffer.
    if (sceVideoOutSubmitFlip(video, back, ORBIS_VIDEO_OUT_FLIP_VSYNC, ++frame) < 0) return;
    for (int i = 0; i < 100; i++) { // give up after about 1 s
        if (sceVideoOutGetFlipStatus(video, &st) >= 0 && st.flipArg >= frame) break;
        sceKernelUsleep(10000);
    }
    back ^= 1;
}
