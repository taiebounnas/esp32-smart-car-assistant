#include "logic.h"

#define SAFE_CM        100
#define VERY_CLOSE_CM   30
#define STOP_CM         10
#define HYSTERESIS     200

int closest_cm(int front, int rear)
{
    if (front == NO_ECHO) return rear;
    if (rear == NO_ECHO) return front;
    return front < rear ? front : rear;
}

zone_t zone_for(int cm)
{
    if (cm == NO_ECHO || cm > SAFE_CM) return ZONE_SAFE;
    return cm > VERY_CLOSE_CM ? ZONE_CLOSE : ZONE_VERY_CLOSE;
}

int beep_period_ms(int cm)
{
    if (cm == NO_ECHO || cm > SAFE_CM) return 0;
    if (cm <= STOP_CM) return 1;
    if (cm <= VERY_CLOSE_CM) return 120;
    /* 30..100 cm maps linearly to 150..600 ms */
    return 150 + (cm - VERY_CLOSE_CM) * 450 / (SAFE_CM - VERY_CLOSE_CM);
}

bool is_dark(int raw, int threshold, bool was_dark)
{
    return was_dark ? raw < threshold + HYSTERESIS : raw < threshold;
}
