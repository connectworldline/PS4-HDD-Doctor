#include <stdint.h>
int gfx_init(void);                       // 0 on success
void gfx_rect(int x, int y, int w, int h, uint32_t rgb);
void gfx_card(int x, int y, int w, int h, int r, uint32_t rgb); // rounded
void gfx_text(int x, int y, int size, uint32_t rgb, const char *utf8);
void gfx_present(void);
