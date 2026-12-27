/* Pure decision logic: no hardware calls, so it can be tested on a PC. */
#pragma once
#include <stdbool.h>

#define NO_ECHO (-1)

typedef enum { ZONE_SAFE, ZONE_CLOSE, ZONE_VERY_CLOSE } zone_t;

/* Smallest valid distance in cm, or NO_ECHO if neither is valid. */
int closest_cm(int front, int rear);
zone_t zone_for(int cm);
/* Beep period in ms. 0 = silent, 1 = continuous tone. */
int beep_period_ms(int cm);
/* Darkness detection with hysteresis to avoid flickering. */
bool is_dark(int raw, int threshold, bool was_dark);
