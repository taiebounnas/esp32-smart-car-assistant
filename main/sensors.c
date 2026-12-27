#include <stdint.h>
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "logic.h"
#include "pins.h"
#include "sensors.h"

#define ECHO_TIMEOUT_US 25000   /* about 4 m */

static adc_oneshot_unit_handle_t adc;
static portMUX_TYPE dht_mux = portMUX_INITIALIZER_UNLOCKED;

void sensors_init(void)
{
    const gpio_config_t trig = {
        .pin_bit_mask = (1ULL << PIN_FRONT_TRIG) | (1ULL << PIN_REAR_TRIG),
        .mode = GPIO_MODE_OUTPUT,
    };
    const gpio_config_t echo = {
        .pin_bit_mask = (1ULL << PIN_FRONT_ECHO) | (1ULL << PIN_REAR_ECHO),
        .mode = GPIO_MODE_INPUT,
    };
    const gpio_config_t dht = {
        .pin_bit_mask = 1ULL << PIN_DHT,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&trig));
    ESP_ERROR_CHECK(gpio_config(&echo));
    ESP_ERROR_CHECK(gpio_config(&dht));
    gpio_set_level(PIN_DHT, 1);

    const adc_oneshot_unit_init_cfg_t unit = { .unit_id = ADC_UNIT_1 };
    const adc_oneshot_chan_cfg_t chan = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12 };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &adc));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, LDR_ADC_CHANNEL, &chan));
}

/* Wait until the pin reaches `level`. Returns false on timeout. */
static bool wait_level(int pin, int level, int timeout_us)
{
    const int64_t start = esp_timer_get_time();
    while (gpio_get_level(pin) != level) {
        if (esp_timer_get_time() - start > timeout_us) return false;
    }
    return true;
}

int ultrasonic_read_cm(int trig_pin, int echo_pin)
{
    /* echo still high from a previous measurement: skip this one */
    if (gpio_get_level(echo_pin)) return NO_ECHO;

    gpio_set_level(trig_pin, 0);
    esp_rom_delay_us(2);
    gpio_set_level(trig_pin, 1);
    esp_rom_delay_us(10);
    gpio_set_level(trig_pin, 0);

    if (!wait_level(echo_pin, 1, ECHO_TIMEOUT_US)) return NO_ECHO;
    const int64_t start = esp_timer_get_time();
    if (!wait_level(echo_pin, 0, ECHO_TIMEOUT_US)) return NO_ECHO;
    /* Sound travels there and back: about 58 us per cm */
    return (int)((esp_timer_get_time() - start) / 58);
}

bool dht11_read(float *temp_c, int *humidity)
{
    uint8_t data[5] = {0};
    bool ok;

    gpio_set_level(PIN_DHT, 0);            /* start signal */
    vTaskDelay(pdMS_TO_TICKS(20));

    portENTER_CRITICAL(&dht_mux);          /* timing sensitive, about 5 ms */
    gpio_set_level(PIN_DHT, 1);            /* release the line */
    ok = wait_level(PIN_DHT, 0, 100) && wait_level(PIN_DHT, 1, 100)
         && wait_level(PIN_DHT, 0, 100);
    for (int i = 0; ok && i < 40; i++) {
        ok = wait_level(PIN_DHT, 1, 100);
        const int64_t start = esp_timer_get_time();
        ok = ok && wait_level(PIN_DHT, 0, 100);
        /* a long high pulse (about 70 us) is a 1, a short one (about 27 us) is a 0 */
        if (ok && esp_timer_get_time() - start > 45) data[i / 8] |= 0x80 >> (i % 8);
    }
    portEXIT_CRITICAL(&dht_mux);

    if (!ok || (uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) return false;

    *humidity = data[0];
    float t = data[2] + (data[3] & 0x0F) * 0.1f;
    *temp_c = (data[3] & 0x80) ? -t : t;
    return true;
}

int light_read_raw(void)
{
    int raw;
    return adc_oneshot_read(adc, LDR_ADC_CHANNEL, &raw) == ESP_OK ? raw : -1;
}
