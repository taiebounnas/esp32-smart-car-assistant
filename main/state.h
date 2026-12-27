/* Data shared between tasks. Always go through state_get / STATE_SET. */
#pragma once
#include <stdbool.h>
#include "freertos/FreeRTOS.h"

typedef struct {
    bool park_on, lights_on;
    int front_cm, rear_cm;
    bool inside_ok, outside_ok;
    float inside_c, outside_c;
    int humidity;
    char ip[16];              /* empty when Wi-Fi is not connected */
} car_state_t;

extern car_state_t car;
extern portMUX_TYPE car_mux;

car_state_t state_get(void);

#define STATE_SET(field, value) do {          \
        portENTER_CRITICAL(&car_mux);         \
        car.field = (value);                  \
        portEXIT_CRITICAL(&car_mux);          \
    } while (0)
