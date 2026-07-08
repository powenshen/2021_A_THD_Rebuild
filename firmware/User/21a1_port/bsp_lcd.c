#include "bsp_lcd.h"

#include <stdbool.h>
#include <string.h>

#define BSP_LCD_CMD_ADDR    ((uint32_t)0x60000000U)
#define BSP_LCD_DATA_ADDR   ((uint32_t)0x60020000U)

#define BSP_LCD_RST_PORT    GPIOE
#define BSP_LCD_RST_PIN     GPIO_PIN_1
#define BSP_LCD_BK_PORT     GPIOD
#define BSP_LCD_BK_PIN      GPIO_PIN_12

#define BSP_LCD_CMD_SET_X               0x2AU
#define BSP_LCD_CMD_SET_Y               0x2BU
#define BSP_LCD_CMD_WRITE_GRAM          0x2CU

#define BSP_LCD_ID_UNKNOWN              0x0000U
#define BSP_LCD_ID_ILI9341              0x9341U
#define BSP_LCD_ID_ST7789V              0x8552U

#define BSP_LCD_FONT_WIDTH              5U
#define BSP_LCD_FONT_HEIGHT             7U

typedef struct {
  char code;
  uint8_t rows[BSP_LCD_FONT_HEIGHT];
} BspLcdGlyph;

static uint16_t g_lcd_id = BSP_LCD_ID_UNKNOWN;
static uint16_t g_lcd_width = 320U;
static uint16_t g_lcd_height = 240U;

static const BspLcdGlyph g_font[] = {
  {' ', {0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U}},
  {'%', {0x19U, 0x19U, 0x02U, 0x04U, 0x08U, 0x13U, 0x13U}},
  {'.', {0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x0CU, 0x0CU}},
  {',', {0x00U, 0x00U, 0x00U, 0x00U, 0x0CU, 0x04U, 0x08U}},
  {':', {0x00U, 0x04U, 0x04U, 0x00U, 0x04U, 0x04U, 0x00U}},
  {'-', {0x00U, 0x00U, 0x00U, 0x1FU, 0x00U, 0x00U, 0x00U}},
  {'+', {0x00U, 0x04U, 0x04U, 0x1FU, 0x04U, 0x04U, 0x00U}},
  {'/', {0x01U, 0x02U, 0x02U, 0x04U, 0x08U, 0x08U, 0x10U}},
  {'0', {0x0EU, 0x11U, 0x13U, 0x15U, 0x19U, 0x11U, 0x0EU}},
  {'1', {0x04U, 0x0CU, 0x14U, 0x04U, 0x04U, 0x04U, 0x1FU}},
  {'2', {0x0EU, 0x11U, 0x01U, 0x02U, 0x04U, 0x08U, 0x1FU}},
  {'3', {0x1EU, 0x01U, 0x01U, 0x0EU, 0x01U, 0x01U, 0x1EU}},
  {'4', {0x02U, 0x06U, 0x0AU, 0x12U, 0x1FU, 0x02U, 0x02U}},
  {'5', {0x1FU, 0x10U, 0x1EU, 0x01U, 0x01U, 0x11U, 0x0EU}},
  {'6', {0x06U, 0x08U, 0x10U, 0x1EU, 0x11U, 0x11U, 0x0EU}},
  {'7', {0x1FU, 0x01U, 0x02U, 0x04U, 0x08U, 0x08U, 0x08U}},
  {'8', {0x0EU, 0x11U, 0x11U, 0x0EU, 0x11U, 0x11U, 0x0EU}},
  {'9', {0x0EU, 0x11U, 0x11U, 0x0FU, 0x01U, 0x02U, 0x1CU}},
  {'A', {0x0EU, 0x11U, 0x11U, 0x1FU, 0x11U, 0x11U, 0x11U}},
  {'B', {0x1EU, 0x11U, 0x11U, 0x1EU, 0x11U, 0x11U, 0x1EU}},
  {'C', {0x0EU, 0x11U, 0x10U, 0x10U, 0x10U, 0x11U, 0x0EU}},
  {'D', {0x1EU, 0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x1EU}},
  {'E', {0x1FU, 0x10U, 0x10U, 0x1EU, 0x10U, 0x10U, 0x1FU}},
  {'F', {0x1FU, 0x10U, 0x10U, 0x1EU, 0x10U, 0x10U, 0x10U}},
  {'G', {0x0EU, 0x11U, 0x10U, 0x17U, 0x11U, 0x11U, 0x0EU}},
  {'H', {0x11U, 0x11U, 0x11U, 0x1FU, 0x11U, 0x11U, 0x11U}},
  {'I', {0x0EU, 0x04U, 0x04U, 0x04U, 0x04U, 0x04U, 0x0EU}},
  {'K', {0x11U, 0x12U, 0x14U, 0x18U, 0x14U, 0x12U, 0x11U}},
  {'L', {0x10U, 0x10U, 0x10U, 0x10U, 0x10U, 0x10U, 0x1FU}},
  {'M', {0x11U, 0x1BU, 0x15U, 0x15U, 0x11U, 0x11U, 0x11U}},
  {'N', {0x11U, 0x19U, 0x15U, 0x13U, 0x11U, 0x11U, 0x11U}},
  {'O', {0x0EU, 0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x0EU}},
  {'P', {0x1EU, 0x11U, 0x11U, 0x1EU, 0x10U, 0x10U, 0x10U}},
  {'R', {0x1EU, 0x11U, 0x11U, 0x1EU, 0x14U, 0x12U, 0x11U}},
  {'S', {0x0FU, 0x10U, 0x10U, 0x0EU, 0x01U, 0x01U, 0x1EU}},
  {'T', {0x1FU, 0x04U, 0x04U, 0x04U, 0x04U, 0x04U, 0x04U}},
  {'U', {0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x0EU}},
  {'V', {0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x0AU, 0x04U}},
  {'W', {0x11U, 0x11U, 0x11U, 0x15U, 0x15U, 0x15U, 0x0AU}},
  {'X', {0x11U, 0x11U, 0x0AU, 0x04U, 0x0AU, 0x11U, 0x11U}},
  {'Y', {0x11U, 0x11U, 0x0AU, 0x04U, 0x04U, 0x04U, 0x04U}},
  {'Z', {0x1FU, 0x01U, 0x02U, 0x04U, 0x08U, 0x10U, 0x1FU}},
};

static void BSP_LCD_Delay(volatile uint32_t count)
{
  while (count > 0U) {
    --count;
  }
}

static void BSP_LCD_WriteCmd(uint16_t cmd)
{
  *(__IO uint16_t *)BSP_LCD_CMD_ADDR = cmd;
}

static void BSP_LCD_WriteData(uint16_t data)
{
  *(__IO uint16_t *)BSP_LCD_DATA_ADDR = data;
}

static uint16_t BSP_LCD_ReadData(void)
{
  return *(__IO uint16_t *)BSP_LCD_DATA_ADDR;
}

static void BSP_LCD_OpenWindow(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
  BSP_LCD_WriteCmd(BSP_LCD_CMD_SET_X);
  BSP_LCD_WriteData((uint16_t)(x >> 8));
  BSP_LCD_WriteData((uint16_t)(x & 0xFFU));
  BSP_LCD_WriteData((uint16_t)((x + width - 1U) >> 8));
  BSP_LCD_WriteData((uint16_t)((x + width - 1U) & 0xFFU));

  BSP_LCD_WriteCmd(BSP_LCD_CMD_SET_Y);
  BSP_LCD_WriteData((uint16_t)(y >> 8));
  BSP_LCD_WriteData((uint16_t)(y & 0xFFU));
  BSP_LCD_WriteData((uint16_t)((y + height - 1U) >> 8));
  BSP_LCD_WriteData((uint16_t)((y + height - 1U) & 0xFFU));
}

static void BSP_LCD_FillColor(uint32_t amount, uint16_t color)
{
  BSP_LCD_WriteCmd(BSP_LCD_CMD_WRITE_GRAM);
  for (uint32_t i = 0U; i < amount; ++i) {
    BSP_LCD_WriteData(color);
  }
}

static uint16_t BSP_LCD_ReadIdInternal(void)
{
  uint16_t id;

  BSP_LCD_WriteCmd(0x04U);
  (void)BSP_LCD_ReadData();
  (void)BSP_LCD_ReadData();
  id = BSP_LCD_ReadData();
  id <<= 8;
  id |= BSP_LCD_ReadData();
  if (id == BSP_LCD_ID_ST7789V) {
    return id;
  }

  BSP_LCD_WriteCmd(0xD3U);
  (void)BSP_LCD_ReadData();
  (void)BSP_LCD_ReadData();
  id = BSP_LCD_ReadData();
  id <<= 8;
  id |= BSP_LCD_ReadData();
  if (id == BSP_LCD_ID_ILI9341) {
    return id;
  }

  return BSP_LCD_ID_UNKNOWN;
}

static void BSP_LCD_ConfigureOrientation(uint8_t scan_mode)
{
  if (scan_mode > 7U) {
    scan_mode = 3U;
  }

  if ((scan_mode & 0x01U) == 0U) {
    g_lcd_width = 240U;
    g_lcd_height = 320U;
  } else {
    g_lcd_width = 320U;
    g_lcd_height = 240U;
  }

  BSP_LCD_WriteCmd(0x36U);
  if (g_lcd_id == BSP_LCD_ID_ILI9341) {
    BSP_LCD_WriteData((uint16_t)(0x08U | (scan_mode << 5)));
  } else {
    BSP_LCD_WriteData((uint16_t)(scan_mode << 5));
  }
}

static void BSP_LCD_RegConfig(void)
{
  g_lcd_id = BSP_LCD_ReadIdInternal();

  BSP_LCD_WriteCmd(0xCFU);
  BSP_LCD_WriteData(0x00U);
  BSP_LCD_WriteData((g_lcd_id == BSP_LCD_ID_ILI9341) ? 0x81U : 0xC1U);
  BSP_LCD_WriteData(0x30U);

  BSP_LCD_WriteCmd(0xEDU);
  BSP_LCD_WriteData(0x64U);
  BSP_LCD_WriteData(0x03U);
  BSP_LCD_WriteData(0x12U);
  BSP_LCD_WriteData(0x81U);

  BSP_LCD_WriteCmd(0xE8U);
  BSP_LCD_WriteData(0x85U);
  BSP_LCD_WriteData(0x10U);
  BSP_LCD_WriteData(0x78U);

  BSP_LCD_WriteCmd(0xCBU);
  BSP_LCD_WriteData(0x39U);
  BSP_LCD_WriteData(0x2CU);
  BSP_LCD_WriteData(0x00U);
  BSP_LCD_WriteData(0x34U);
  BSP_LCD_WriteData(0x02U);

  BSP_LCD_WriteCmd(0xF7U);
  BSP_LCD_WriteData(0x20U);

  BSP_LCD_WriteCmd(0xEAU);
  BSP_LCD_WriteData(0x00U);
  BSP_LCD_WriteData(0x00U);

  BSP_LCD_WriteCmd(0xC0U);
  BSP_LCD_WriteData((g_lcd_id == BSP_LCD_ID_ILI9341) ? 0x35U : 0x21U);
  BSP_LCD_WriteCmd(0xC1U);
  BSP_LCD_WriteData(0x11U);

  BSP_LCD_WriteCmd(0xC5U);
  if (g_lcd_id == BSP_LCD_ID_ILI9341) {
    BSP_LCD_WriteData(0x45U);
    BSP_LCD_WriteData(0x45U);
  } else {
    BSP_LCD_WriteData(0x2DU);
    BSP_LCD_WriteData(0x33U);
  }

  BSP_LCD_WriteCmd(0x3AU);
  BSP_LCD_WriteData(0x55U);

  BSP_LCD_WriteCmd(0xB1U);
  BSP_LCD_WriteData(0x00U);
  BSP_LCD_WriteData((g_lcd_id == BSP_LCD_ID_ILI9341) ? 0x1BU : 0x17U);

  BSP_LCD_WriteCmd(0xB6U);
  BSP_LCD_WriteData(0x0AU);
  BSP_LCD_WriteData(0xA2U);

  BSP_LCD_WriteCmd(0xF2U);
  BSP_LCD_WriteData(0x00U);
  BSP_LCD_WriteCmd(0x26U);
  BSP_LCD_WriteData(0x01U);

  BSP_LCD_WriteCmd(0x11U);
  BSP_LCD_Delay(0x2BFFCU);
  BSP_LCD_WriteCmd(0x29U);
  BSP_LCD_ConfigureOrientation(3U);
  BSP_LCD_WriteCmd(BSP_LCD_CMD_WRITE_GRAM);
}

static const uint8_t *BSP_LCD_FindGlyph(char ch)
{
  for (uint32_t i = 0U; i < (sizeof(g_font) / sizeof(g_font[0])); ++i) {
    if (g_font[i].code == ch) {
      return g_font[i].rows;
    }
  }
  return g_font[0].rows;
}

static void BSP_LCD_DrawChar(uint16_t x,
                             uint16_t y,
                             char ch,
                             uint16_t fg_color,
                             uint16_t bg_color,
                             uint8_t scale)
{
  const uint8_t *glyph = BSP_LCD_FindGlyph(ch);

  for (uint8_t row = 0U; row < BSP_LCD_FONT_HEIGHT; ++row) {
    for (uint8_t col = 0U; col < BSP_LCD_FONT_WIDTH; ++col) {
      uint16_t pixel_color =
        ((glyph[row] & (uint8_t)(1U << (BSP_LCD_FONT_WIDTH - 1U - col))) != 0U) ?
        fg_color : bg_color;
      BSP_LCD_FillRect((uint16_t)(x + col * scale),
                       (uint16_t)(y + row * scale),
                       scale,
                       scale,
                       pixel_color);
    }
  }

  BSP_LCD_FillRect((uint16_t)(x + BSP_LCD_FONT_WIDTH * scale),
                   y,
                   scale,
                   (uint16_t)(BSP_LCD_FONT_HEIGHT * scale),
                   bg_color);
}

void BSP_LCD_BusInit(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_FSMC_CLK_ENABLE();
  __HAL_RCC_AFIO_CLK_ENABLE();

  GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
                        GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                        GPIO_PIN_11 | GPIO_PIN_14 | GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                        GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
                        GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = BSP_LCD_RST_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(BSP_LCD_RST_PORT, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = BSP_LCD_BK_PIN;
  HAL_GPIO_Init(BSP_LCD_BK_PORT, &GPIO_InitStruct);

  HAL_GPIO_WritePin(BSP_LCD_BK_PORT, BSP_LCD_BK_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(BSP_LCD_RST_PORT, BSP_LCD_RST_PIN, GPIO_PIN_SET);

  FSMC_Bank1->BTCR[0] = 0x00001011U;
  FSMC_Bank1->BTCR[1] = 0x00010400U;
  __HAL_AFIO_FSMCNADV_DISCONNECTED();
}

void BSP_LCD_BacklightOn(void)
{
  HAL_GPIO_WritePin(BSP_LCD_BK_PORT, BSP_LCD_BK_PIN, GPIO_PIN_RESET);
}

void BSP_LCD_BacklightOff(void)
{
  HAL_GPIO_WritePin(BSP_LCD_BK_PORT, BSP_LCD_BK_PIN, GPIO_PIN_SET);
}

void BSP_LCD_Init(void)
{
  BSP_LCD_BusInit();
  HAL_Delay(80U);
  BSP_LCD_BacklightOn();
  HAL_GPIO_WritePin(BSP_LCD_RST_PORT, BSP_LCD_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(50U);
  HAL_GPIO_WritePin(BSP_LCD_RST_PORT, BSP_LCD_RST_PIN, GPIO_PIN_SET);
  HAL_Delay(50U);
  BSP_LCD_RegConfig();
  BSP_LCD_FillScreen(BSP_LCD_COLOR_BLACK);
}

uint16_t BSP_LCD_GetId(void)
{
  return g_lcd_id;
}

uint16_t BSP_LCD_GetWidth(void)
{
  return g_lcd_width;
}

uint16_t BSP_LCD_GetHeight(void)
{
  return g_lcd_height;
}

void BSP_LCD_FillScreen(uint16_t color)
{
  BSP_LCD_FillRect(0U, 0U, g_lcd_width, g_lcd_height, color);
}

void BSP_LCD_FillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
  if ((x >= g_lcd_width) || (y >= g_lcd_height) || (width == 0U) || (height == 0U)) {
    return;
  }
  if ((uint32_t)x + width > g_lcd_width) {
    width = (uint16_t)(g_lcd_width - x);
  }
  if ((uint32_t)y + height > g_lcd_height) {
    height = (uint16_t)(g_lcd_height - y);
  }

  BSP_LCD_OpenWindow(x, y, width, height);
  BSP_LCD_FillColor((uint32_t)width * height, color);
}

void BSP_LCD_DrawRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
  if ((width < 2U) || (height < 2U)) {
    BSP_LCD_FillRect(x, y, width, height, color);
    return;
  }
  BSP_LCD_FillRect(x, y, width, 1U, color);
  BSP_LCD_FillRect(x, (uint16_t)(y + height - 1U), width, 1U, color);
  BSP_LCD_FillRect(x, y, 1U, height, color);
  BSP_LCD_FillRect((uint16_t)(x + width - 1U), y, 1U, height, color);
}

void BSP_LCD_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
  int32_t dx = (x1 > x0) ? (int32_t)(x1 - x0) : (int32_t)(x0 - x1);
  int32_t sx = (x0 < x1) ? 1 : -1;
  int32_t dy = -((y1 > y0) ? (int32_t)(y1 - y0) : (int32_t)(y0 - y1));
  int32_t sy = (y0 < y1) ? 1 : -1;
  int32_t err = dx + dy;
  int32_t x = x0;
  int32_t y = y0;

  while (true) {
    BSP_LCD_FillRect((uint16_t)x, (uint16_t)y, 1U, 1U, color);
    if ((x == x1) && (y == y1)) {
      break;
    }
    {
      int32_t e2 = 2 * err;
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
}

void BSP_LCD_DrawString(uint16_t x,
                        uint16_t y,
                        const char *text,
                        uint16_t fg_color,
                        uint16_t bg_color,
                        uint8_t scale)
{
  uint16_t cursor_x = x;

  if ((text == NULL) || (scale == 0U)) {
    return;
  }

  while (*text != '\0') {
    BSP_LCD_DrawChar(cursor_x, y, *text, fg_color, bg_color, scale);
    cursor_x = (uint16_t)(cursor_x + (BSP_LCD_FONT_WIDTH + 1U) * scale);
    ++text;
  }
}

void BSP_LCD_DrawStringCentered(uint16_t x,
                                uint16_t y,
                                uint16_t width,
                                const char *text,
                                uint16_t fg_color,
                                uint16_t bg_color,
                                uint8_t scale)
{
  uint16_t text_width;
  uint16_t start_x = x;

  if ((text == NULL) || (scale == 0U)) {
    return;
  }

  text_width = (uint16_t)(strlen(text) * (BSP_LCD_FONT_WIDTH + 1U) * scale);
  if ((text_width > 0U) && (text_width >= scale)) {
    text_width = (uint16_t)(text_width - scale);
  }
  if (text_width < width) {
    start_x = (uint16_t)(x + (width - text_width) / 2U);
  }

  BSP_LCD_DrawString(start_x, y, text, fg_color, bg_color, scale);
}
