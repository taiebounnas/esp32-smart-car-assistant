#pragma once

#define PIN_DHT          4
#define PIN_FRONT_TRIG  13
#define PIN_FRONT_ECHO  34   /* through 1k/2k divider */
#define PIN_REAR_TRIG   14
#define PIN_REAR_ECHO   35   /* through 1k/2k divider */
#define PIN_BUZZER      25
#define PIN_LED_GREEN   16
#define PIN_LED_YELLOW  17
#define PIN_LED_RED     18
#define PIN_LIGHT_LEFT  19
#define PIN_LIGHT_RIGHT 23
#define PIN_BUTTON      27   /* to GND */
#define PIN_I2C_SDA     21
#define PIN_I2C_SCL     22
/* Light sensor: GPIO 32 = ADC1 channel 4 (ADC1 works while Wi-Fi is on) */
#define LDR_ADC_CHANNEL ADC_CHANNEL_4
