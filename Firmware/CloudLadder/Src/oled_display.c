#include "oled_display.h"

#include "serial_control.h"

#include <stdio.h>
#include <string.h>

#define OLED_WIDTH 128U
#define OLED_ADDRESS 0x3CU

extern I2C_HandleTypeDef hi2c2;
extern UART_HandleTypeDef huart2;

static bool oled_ready;
static bool tilt_valid;
static int16_t tilt_tenths_deg;
static bool line_valid[4];
static char previous_line[4][22];

static bool OledWrite(uint8_t control, const uint8_t *data, uint16_t length)
{
  uint8_t packet[OLED_WIDTH + 1U];

  if (length > OLED_WIDTH)
  {
    return false;
  }
  packet[0] = control;
  memcpy(&packet[1], data, length);
  return HAL_I2C_Master_Transmit(&hi2c2, (uint16_t)(OLED_ADDRESS << 1U),
                                packet, (uint16_t)(length + 1U), 50U) == HAL_OK;
}

static bool OledCommand(uint8_t command)
{
  return OledWrite(0x00U, &command, 1U);
}

static const uint8_t *OledGlyph(char character)
{
  static const uint8_t blank[5] = {0,0,0,0,0};
  static const uint8_t digits[10][5] = {
      {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
      {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
      {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
      {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
      {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E}};
  static const uint8_t glyph_a[5] = {0x7E,0x11,0x11,0x11,0x7E};
  static const uint8_t glyph_d[5] = {0x41,0x7F,0x41,0x00,0x00};
  static const uint8_t glyph_e[5] = {0x7F,0x49,0x49,0x49,0x41};
  static const uint8_t glyph_g[5] = {0x3E,0x41,0x49,0x49,0x7A};
  static const uint8_t glyph_h[5] = {0x7F,0x08,0x08,0x08,0x7F};
  static const uint8_t glyph_i[5] = {0x00,0x41,0x7F,0x41,0x00};
  static const uint8_t glyph_l[5] = {0x7F,0x40,0x40,0x40,0x40};
  static const uint8_t glyph_m[5] = {0x7F,0x02,0x0C,0x02,0x7F};
  static const uint8_t glyph_n[5] = {0x7F,0x04,0x08,0x10,0x7F};
  static const uint8_t glyph_o[5] = {0x3E,0x41,0x41,0x41,0x3E};
  static const uint8_t glyph_r[5] = {0x7F,0x09,0x19,0x29,0x46};
  static const uint8_t glyph_s[5] = {0x46,0x49,0x49,0x49,0x31};
  static const uint8_t glyph_t[5] = {0x01,0x01,0x7F,0x01,0x01};
  static const uint8_t glyph_x[5] = {0x63,0x14,0x08,0x14,0x63};
  static const uint8_t glyph_v[5] = {0x1F,0x20,0x40,0x20,0x1F};
  static const uint8_t glyph_colon[5] = {0x00,0x36,0x36,0x00,0x00};
  static const uint8_t glyph_dash[5] = {0x08,0x08,0x08,0x08,0x08};
  static const uint8_t glyph_dot[5] = {0x00,0x60,0x60,0x00,0x00};

  if (character >= '0' && character <= '9')
  {
    return digits[character - '0'];
  }
  switch (character)
  {
    case 'A': return glyph_a;
    case 'D': return glyph_d;
    case 'E': return glyph_e;
    case 'G': return glyph_g;
    case 'H': return glyph_h;
    case 'I': return glyph_i;
    case 'L': return glyph_l;
    case 'M': return glyph_m;
    case 'N': return glyph_n;
    case 'O': return glyph_o;
    case 'R': return glyph_r;
    case 'S': return glyph_s;
    case 'T': return glyph_t;
    case 'V': return glyph_v;
    case 'X': return glyph_x;
    case ':': return glyph_colon;
    case '-': return glyph_dash;
    case '.': return glyph_dot;
    default: return blank;
  }
}

static void OledDrawLine(uint8_t page, const char *text)
{
  uint8_t pixels[OLED_WIDTH];
  uint16_t x = 0U;
  const char *cursor = text;

  memset(pixels, 0, sizeof(pixels));
  while (*cursor != '\0' && x + 6U <= OLED_WIDTH)
  {
    const uint8_t *glyph = OledGlyph(*cursor++);
    memcpy(&pixels[x], glyph, 5U);
    x += 6U;
  }

  (void)OledCommand((uint8_t)(0xB0U | page));
  (void)OledCommand(0x00U);
  (void)OledCommand(0x10U);
  (void)OledWrite(0x40U, pixels, (uint16_t)sizeof(pixels));
}

static void OledSetLine(uint8_t page, const char *text)
{
  uint8_t line_index = page;

  if (line_index >= 4U || (line_valid[line_index] && strcmp(previous_line[line_index], text) == 0))
  {
    return;
  }
  (void)snprintf(previous_line[line_index], sizeof(previous_line[line_index]), "%s", text);
  line_valid[line_index] = true;
  OledDrawLine((uint8_t)(line_index * 2U), previous_line[line_index]);
}

bool OledDisplay_Init(void)
{
  static const uint8_t init_sequence[] = {
      0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
      0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8, 0xDA, 0x12,
      0x81, 0x7F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF};
  uint8_t index;
  char response[64];

  oled_ready = false;
  memset(line_valid, 0, sizeof(line_valid));
  if (HAL_I2C_IsDeviceReady(&hi2c2, (uint16_t)(OLED_ADDRESS << 1U), 2U, 50U) != HAL_OK)
  {
    static const char missing[] = "OLED I2C2 PB10/PB11: no ACK at 0x3C\r\n";
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)missing,
                            (uint16_t)(sizeof(missing) - 1U), 100U);
    return false;
  }
  oled_ready = true;

  (void)snprintf(response, sizeof(response), "OLED I2C2 PB10/PB11 ACK at 0x%02X\r\n",
                 (unsigned int)OLED_ADDRESS);
  (void)HAL_UART_Transmit(&huart2, (uint8_t *)response,
                          (uint16_t)strlen(response), 100U);

  for (index = 0U; index < sizeof(init_sequence); index++)
  {
    if (!OledCommand(init_sequence[index]))
    {
      oled_ready = false;
      return false;
    }
  }
  memset(line_valid, 0, sizeof(line_valid));
  return true;
}

void OledDisplay_Process(void)
{
  char line[22];
  uint16_t height_mm = 0U;
  uint16_t span_mm = 0U;
  bool target_valid;
  static uint32_t last_refresh_ms = 0U;
  uint32_t now_ms = HAL_GetTick();

  if (!oled_ready)
  {
    return;
  }

  /* 限流：整屏刷新在 100 kHz I2C 下要十几毫秒，会拖慢调平控制周期。
   * 200 ms 一刷，既看得清又不会抢占闭环时间。 */
  if ((now_ms - last_refresh_ms) < 200U)
  {
    return;
  }
  last_refresh_ms = now_ms;

  target_valid = SerialControl_GetTargetPosition(&height_mm, &span_mm);
  (void)snprintf(line, sizeof(line), "MODE: %s", SerialControl_GetModeName());
  OledSetLine(0U, line);

  if (target_valid)
  {
    (void)snprintf(line, sizeof(line), "H: %u MM", (unsigned int)height_mm);
  }
  else
  {
    (void)snprintf(line, sizeof(line), "H: ---- MM");
  }
  OledSetLine(1U, line);

  if (target_valid)
  {
    (void)snprintf(line, sizeof(line), "D: %u MM", (unsigned int)span_mm);
  }
  else
  {
    (void)snprintf(line, sizeof(line), "D: ---- MM");
  }
  OledSetLine(2U, line);

  if (tilt_valid)
  {
    int32_t magnitude = (tilt_tenths_deg < 0) ? -(int32_t)tilt_tenths_deg : tilt_tenths_deg;
    (void)snprintf(line, sizeof(line), "MAX: %s%ld.%ld DEG",
                   (tilt_tenths_deg < 0) ? "-" : "",
                   (long)(magnitude / 10), (long)(magnitude % 10));
  }
  else
  {
    (void)snprintf(line, sizeof(line), "MAX: --.- DEG");
  }
  OledSetLine(3U, line);
}

void OledDisplay_SetTiltTenths(int16_t angle, bool valid)
{
  if (tilt_tenths_deg != angle || tilt_valid != valid)
  {
    tilt_tenths_deg = angle;
    tilt_valid = valid;
    line_valid[3] = false;
  }
}

bool OledDisplay_IsReady(void)
{
  return oled_ready;
}
