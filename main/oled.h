/* Minimal text driver for a 128x64 SSD1306 I2C screen. */
#pragma once
#include <stdbool.h>

bool oled_init(void);
void oled_clear(void);
/* row 0..7. Supports space % - . / : 0-9 A-Z */
void oled_text(int row, const char *text);
void oled_show(void);
