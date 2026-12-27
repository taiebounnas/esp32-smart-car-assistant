/* Smart car prototype: park assist, automatic lights, climate and Wi-Fi dashboard. */
#include <stdio.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "logic.h"
#include "net.h"
#include "oled.h"
#include "pins.h"
#include "sensors.h"
#include "state.h"

car_state_t car = { .front_cm = NO_ECHO, .rear_cm = NO_ECHO };
portMUX_TYPE car_mux = portMUX_INITIALIZER_UNLOCKED;

#ifdef CONFIG_CAR_BUZZER_ACTIVE_LOW
#define BUZZER_ON 0
#else
#define BUZZER_ON 1
#endif

car_state_t state_get(void)
{
    portENTER_CRITICAL(&car_mux);
    const car_state_t copy = car;
    portEXIT_CRITICAL(&car_mux);
    return copy;
}

static void outputs_init(void)
{
    const gpio_config_t out = {
        .pin_bit_mask = (1ULL << PIN_BUZZER) | (1ULL << PIN_LED_GREEN)
                        | (1ULL << PIN_LED_YELLOW) | (1ULL << PIN_LED_RED)
                        | (1ULL << PIN_LIGHT_LEFT) | (1ULL << PIN_LIGHT_RIGHT),
        .mode = GPIO_MODE_OUTPUT,
    };
    const gpio_config_t button = {
        .pin_bit_mask = 1ULL << PIN_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&out));
    gpio_set_level(PIN_BUZZER, !BUZZER_ON);
    ESP_ERROR_CHECK(gpio_config(&button));
}

/* Every 10 ms: button, distance LEDs, buzzer and headlights */
static void control_task(void *arg)
{
    bool park = false, dark = false;
    int stable = 1, last = 1, count = 0, phase_ms = 0, ticks = 0;

    for (;;) {
        /* button debounce: accept a level after 30 ms without change */
        const int level = gpio_get_level(PIN_BUTTON);
        count = (level == last) ? count + 1 : 0;
        last = level;
        if (count >= 3 && level != stable) {
            stable = level;
            if (stable == 0) {
                park = !park;
                STATE_SET(park_on, park);
                STATE_SET(front_cm, NO_ECHO);
                STATE_SET(rear_cm, NO_ECHO);
            }
        }

        const car_state_t s = state_get();
        const int cm = park ? closest_cm(s.front_cm, s.rear_cm) : NO_ECHO;
        const zone_t zone = zone_for(cm);
        gpio_set_level(PIN_LED_GREEN, park && zone == ZONE_SAFE);
        gpio_set_level(PIN_LED_YELLOW, park && zone == ZONE_CLOSE);
        gpio_set_level(PIN_LED_RED, park && zone == ZONE_VERY_CLOSE);

        const int period = beep_period_ms(cm);
        phase_ms = period > 1 ? (phase_ms + 10) % period : 0;
        const bool beep = period == 1 || (period > 1 && phase_ms < 60);
        gpio_set_level(PIN_BUZZER, beep ? BUZZER_ON : !BUZZER_ON);

        const int raw = light_read_raw();
        if (raw >= 0) dark = is_dark(raw, CONFIG_CAR_DARK_THRESHOLD, dark);
        /* every 2 s, print the value to help choose the darkness threshold */
        if (++ticks >= 200) {
            ticks = 0;
            ESP_LOGI("light", "raw=%d", raw);
        }
        const bool lights = park && dark;
        gpio_set_level(PIN_LIGHT_LEFT, lights);
        gpio_set_level(PIN_LIGHT_RIGHT, lights);
        STATE_SET(lights_on, lights);

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/* Ultrasonic sensors one after the other (no crosstalk) and DHT11 every 3 s */
static void sensor_task(void *arg)
{
    TickType_t last_dht = xTaskGetTickCount();
    int dht_failures = 0;

    for (;;) {
        if (state_get().park_on) {
            const int front = ultrasonic_read_cm(PIN_FRONT_TRIG, PIN_FRONT_ECHO);
            STATE_SET(front_cm, front);
            vTaskDelay(pdMS_TO_TICKS(40));
            const int rear = ultrasonic_read_cm(PIN_REAR_TRIG, PIN_REAR_ECHO);
            STATE_SET(rear_cm, rear);
        }
        if (xTaskGetTickCount() - last_dht >= pdMS_TO_TICKS(3000)) {
            last_dht = xTaskGetTickCount();
            float t;
            int h;
            if (dht11_read(&t, &h)) {
                STATE_SET(inside_c, t);
                STATE_SET(humidity, h);
                STATE_SET(inside_ok, true);
                dht_failures = 0;
            } else if (++dht_failures >= 3) {
                STATE_SET(inside_ok, false);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(40));
    }
}

static void distance_text(char *out, size_t n, const char *name, bool park, int cm)
{
    if (!park) snprintf(out, n, "%s: OFF", name);
    else if (cm == NO_ECHO) snprintf(out, n, "%s: --", name);
    else snprintf(out, n, "%s: %d CM", name, cm);
}

static void display_task(void *arg)
{
    char line[32];
    for (;;) {
        const car_state_t s = state_get();
        oled_clear();

        if (s.inside_ok) snprintf(line, sizeof(line), "INT:%.0fC  HUM:%d%%", s.inside_c, s.humidity);
        else snprintf(line, sizeof(line), "INT:--  HUM:--");
        oled_text(0, line);

        if (s.outside_ok) snprintf(line, sizeof(line), "EXT:%.0fC", s.outside_c);
        else snprintf(line, sizeof(line), "EXT:--");
        oled_text(1, line);

        snprintf(line, sizeof(line), "PARC:%s  FEUX:%s",
                 s.park_on ? "ON" : "OFF", s.lights_on ? "ON" : "OFF");
        oled_text(3, line);

        distance_text(line, sizeof(line), "AVANT", s.park_on, s.front_cm);
        oled_text(4, line);
        distance_text(line, sizeof(line), "ARRIERE", s.park_on, s.rear_cm);
        oled_text(5, line);

        snprintf(line, sizeof(line), "WIFI: %s", s.ip[0] ? s.ip : "--");
        oled_text(7, line);

        oled_show();
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

void app_main(void)
{
    outputs_init();
    sensors_init();
    /* Timing-sensitive sensor readings get core 1 to themselves */
    xTaskCreatePinnedToCore(sensor_task, "sensors", 4096, NULL, 4, NULL, 1);
    xTaskCreatePinnedToCore(control_task, "control", 4096, NULL, 5, NULL, 0);
    if (oled_init()) xTaskCreate(display_task, "display", 4096, NULL, 2, NULL);
    else ESP_LOGW("main", "OLED not found, continuing without it");
    net_start();
}
