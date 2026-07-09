#include "ssd1309_i2c.h"

#include <stddef.h>
#include <string.h>

#include "mspm0_platform.h"

#define SSD1309_ADDR_7BIT (0x3CU)
#define SSD1309_CONTROL_COMMAND (0x00U)
#define SSD1309_CONTROL_DATA (0x40U)
#define SSD1309_PAGE_COUNT (8U)
#define SSD1309_PAGE_BYTES (SSD1309_WIDTH)
#define SSD1309_I2C_CHUNK_DATA (16U)

static uint8_t s_framebuffer[SSD1309_WIDTH * SSD1309_PAGE_COUNT];
static bool s_available;

static bool write_command(uint8_t command)
{
    uint8_t packet[2] = {SSD1309_CONTROL_COMMAND, command};
    return mspm0_platform_i2c_write(SSD1309_ADDR_7BIT, packet, sizeof(packet));
}

static bool write_commands(const uint8_t *commands, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        if (!write_command(commands[i])) {
            return false;
        }
    }
    return true;
}

static uint8_t font5x7(char c, uint8_t column)
{
    static const uint8_t digits[10][5] = {
        {0x3E, 0x51, 0x49, 0x45, 0x3E},
        {0x00, 0x42, 0x7F, 0x40, 0x00},
        {0x42, 0x61, 0x51, 0x49, 0x46},
        {0x21, 0x41, 0x45, 0x4B, 0x31},
        {0x18, 0x14, 0x12, 0x7F, 0x10},
        {0x27, 0x45, 0x45, 0x45, 0x39},
        {0x3C, 0x4A, 0x49, 0x49, 0x30},
        {0x01, 0x71, 0x09, 0x05, 0x03},
        {0x36, 0x49, 0x49, 0x49, 0x36},
        {0x06, 0x49, 0x49, 0x29, 0x1E},
    };

    if (column >= 5U) {
        return 0x00;
    }

    if ((c >= '0') && (c <= '9')) {
        return digits[c - '0'][column];
    }

    switch (c) {
        case 'A': {
            const uint8_t glyph[5] = {0x7E, 0x11, 0x11, 0x11, 0x7E};
            return glyph[column];
        }
        case 'D': {
            const uint8_t glyph[5] = {0x7F, 0x41, 0x41, 0x22, 0x1C};
            return glyph[column];
        }
        case 'F': {
            const uint8_t glyph[5] = {0x7F, 0x09, 0x09, 0x09, 0x01};
            return glyph[column];
        }
        case 'H': {
            const uint8_t glyph[5] = {0x7F, 0x08, 0x08, 0x08, 0x7F};
            return glyph[column];
        }
        case 'K': {
            const uint8_t glyph[5] = {0x7F, 0x08, 0x14, 0x22, 0x41};
            return glyph[column];
        }
        case 'M': {
            const uint8_t glyph[5] = {0x7F, 0x02, 0x0C, 0x02, 0x7F};
            return glyph[column];
        }
        case 'R': {
            const uint8_t glyph[5] = {0x7F, 0x09, 0x19, 0x29, 0x46};
            return glyph[column];
        }
        case 'S': {
            const uint8_t glyph[5] = {0x46, 0x49, 0x49, 0x49, 0x31};
            return glyph[column];
        }
        case 'T': {
            const uint8_t glyph[5] = {0x01, 0x01, 0x7F, 0x01, 0x01};
            return glyph[column];
        }
        case 'U': {
            const uint8_t glyph[5] = {0x3F, 0x40, 0x40, 0x40, 0x3F};
            return glyph[column];
        }
        case 'V': {
            const uint8_t glyph[5] = {0x1F, 0x20, 0x40, 0x20, 0x1F};
            return glyph[column];
        }
        case 'X': {
            const uint8_t glyph[5] = {0x63, 0x14, 0x08, 0x14, 0x63};
            return glyph[column];
        }
        case 'Y': {
            const uint8_t glyph[5] = {0x07, 0x08, 0x70, 0x08, 0x07};
            return glyph[column];
        }
        case '.': {
            const uint8_t glyph[5] = {0x00, 0x60, 0x60, 0x00, 0x00};
            return glyph[column];
        }
        case '%': {
            const uint8_t glyph[5] = {0x23, 0x13, 0x08, 0x64, 0x62};
            return glyph[column];
        }
        case ':': {
            const uint8_t glyph[5] = {0x00, 0x36, 0x36, 0x00, 0x00};
            return glyph[column];
        }
        case '-': {
            const uint8_t glyph[5] = {0x08, 0x08, 0x08, 0x08, 0x08};
            return glyph[column];
        }
        case ' ': {
            return 0x00;
        }
        default: {
            const uint8_t glyph[5] = {0x7F, 0x41, 0x5D, 0x41, 0x7F};
            return glyph[column];
        }
    }
}

bool ssd1309_init(void)
{
    static const uint8_t init_commands[] = {
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14,
        0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1,
        0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF,
    };

    s_available = write_commands(init_commands, sizeof(init_commands));
    if (s_available) {
        ssd1309_clear();
        s_available = ssd1309_flush();
    }

    return s_available;
}

bool ssd1309_is_available(void)
{
    return s_available;
}

void ssd1309_clear(void)
{
    memset(s_framebuffer, 0, sizeof(s_framebuffer));
}

void ssd1309_draw_pixel(uint8_t x, uint8_t y, bool on)
{
    if ((x >= SSD1309_WIDTH) || (y >= SSD1309_HEIGHT)) {
        return;
    }

    const uint16_t index = (uint16_t) x + ((uint16_t) (y / 8U) * SSD1309_WIDTH);
    const uint8_t mask = (uint8_t) (1U << (y & 0x07U));
    if (on) {
        s_framebuffer[index] |= mask;
    } else {
        s_framebuffer[index] &= (uint8_t) ~mask;
    }
}

void ssd1309_draw_line(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, bool on)
{
    int16_t dx = (x0 < x1) ? (int16_t) (x1 - x0) : (int16_t) (x0 - x1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = (y0 < y1) ? (int16_t) (y0 - y1) : (int16_t) (y1 - y0);
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx + dy;
    int16_t x = x0;
    int16_t y = y0;

    while (true) {
        ssd1309_draw_pixel((uint8_t) x, (uint8_t) y, on);
        if ((x == x1) && (y == y1)) {
            break;
        }
        int16_t e2 = (int16_t) (2 * err);
        if (e2 >= dy) {
            err += dy;
            x += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y += sy;
        }
    }
}

void ssd1309_draw_char(uint8_t x, uint8_t y, char c)
{
    for (uint8_t col = 0; col < 5U; col++) {
        uint8_t bits = font5x7(c, col);
        for (uint8_t row = 0; row < 7U; row++) {
            if ((bits & (1U << row)) != 0U) {
                ssd1309_draw_pixel((uint8_t) (x + col), (uint8_t) (y + row), true);
            }
        }
    }
}

void ssd1309_draw_text(uint8_t x, uint8_t y, const char *text)
{
    uint8_t cursor = x;
    while ((text != NULL) && (*text != '\0') && (cursor < (SSD1309_WIDTH - 5U))) {
        ssd1309_draw_char(cursor, y, *text);
        cursor = (uint8_t) (cursor + 6U);
        text++;
    }
}

bool ssd1309_flush(void)
{
    if (!s_available) {
        return false;
    }

    for (uint8_t page = 0; page < SSD1309_PAGE_COUNT; page++) {
        uint8_t page_commands[] = {
            (uint8_t) (0xB0U + page),
            0x00,
            0x10,
        };
        if (!write_commands(page_commands, sizeof(page_commands))) {
            s_available = false;
            return false;
        }

        for (uint8_t offset = 0; offset < SSD1309_PAGE_BYTES; offset += SSD1309_I2C_CHUNK_DATA) {
            uint8_t packet[1U + SSD1309_I2C_CHUNK_DATA];
            packet[0] = SSD1309_CONTROL_DATA;
            memcpy(&packet[1], &s_framebuffer[(page * SSD1309_WIDTH) + offset],
                   SSD1309_I2C_CHUNK_DATA);
            if (!mspm0_platform_i2c_write(SSD1309_ADDR_7BIT, packet, sizeof(packet))) {
                s_available = false;
                return false;
            }
        }
    }

    return true;
}
