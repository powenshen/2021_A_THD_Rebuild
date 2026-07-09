#ifndef SSD1309_I2C_H
#define SSD1309_I2C_H

#include <stdbool.h>
#include <stdint.h>

#define SSD1309_WIDTH (128U)
#define SSD1309_HEIGHT (64U)

bool ssd1309_init(void);
bool ssd1309_is_available(void);
void ssd1309_clear(void);
void ssd1309_draw_pixel(uint8_t x, uint8_t y, bool on);
void ssd1309_draw_line(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, bool on);
void ssd1309_draw_char(uint8_t x, uint8_t y, char c);
void ssd1309_draw_text(uint8_t x, uint8_t y, const char *text);
bool ssd1309_flush(void);

#endif
