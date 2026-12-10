// Host stand-ins for the LilyGo-EPD47 framebuffer drawing functions that
// ui.cpp and font.c use. Same semantics as epd_driver.c: 4 bits per pixel,
// two pixels per byte, color given as 8 bits of which the top 4 count.
#include <stdlib.h>
#include "epd_driver.h"

#define max(a, b) ((a) > (b) ? (a) : (b))
#define min(a, b) ((a) < (b) ? (a) : (b))

void epd_draw_pixel(int32_t x, int32_t y, uint8_t color, uint8_t *fb) {
    if (x < 0 || x >= EPD_WIDTH || y < 0 || y >= EPD_HEIGHT) return;
    uint8_t *p = &fb[y * EPD_WIDTH / 2 + x / 2];
    if (x % 2) *p = (*p & 0x0F) | (color & 0xF0);
    else *p = (*p & 0xF0) | (color >> 4);
}
void epd_draw_hline(int32_t x, int32_t y, int32_t len, uint8_t color, uint8_t *fb) {
    for (int32_t i = 0; i < len; i++) epd_draw_pixel(x + i, y, color, fb);
}
void epd_draw_vline(int32_t x, int32_t y, int32_t len, uint8_t color, uint8_t *fb) {
    for (int32_t i = 0; i < len; i++) epd_draw_pixel(x, y + i, color, fb);
}
void epd_draw_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t color, uint8_t *fb) {
    epd_draw_hline(x, y, w, color, fb);
    epd_draw_hline(x, y + h - 1, w, color, fb);
    epd_draw_vline(x, y, h, color, fb);
    epd_draw_vline(x + w - 1, y, h, color, fb);
}
void epd_fill_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t color, uint8_t *fb) {
    for (int32_t i = y; i < y + h; i++) epd_draw_hline(x, i, w, color, fb);
}
void epd_draw_image(Rect_t area, uint8_t *data, DrawMode_t mode) {
    (void)area; (void)data; (void)mode; // only used when drawing without a framebuffer
}
void epd_draw_circle(int32_t x0, int32_t y0, int32_t r, uint8_t color, uint8_t *fb) {
    // Midpoint circle, as in epd_driver.c.
    int32_t f = 1 - r, ddx = 1, ddy = -2 * r, x = 0, y = r;
    epd_draw_pixel(x0, y0 + r, color, fb);
    epd_draw_pixel(x0, y0 - r, color, fb);
    epd_draw_pixel(x0 + r, y0, color, fb);
    epd_draw_pixel(x0 - r, y0, color, fb);
    while (x < y) {
        if (f >= 0) { y--; ddy += 2; f += ddy; }
        x++; ddx += 2; f += ddx;
        epd_draw_pixel(x0 + x, y0 + y, color, fb); epd_draw_pixel(x0 - x, y0 + y, color, fb);
        epd_draw_pixel(x0 + x, y0 - y, color, fb); epd_draw_pixel(x0 - x, y0 - y, color, fb);
        epd_draw_pixel(x0 + y, y0 + x, color, fb); epd_draw_pixel(x0 - y, y0 + x, color, fb);
        epd_draw_pixel(x0 + y, y0 - x, color, fb); epd_draw_pixel(x0 - y, y0 - x, color, fb);
    }
}
