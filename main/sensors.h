#pragma once
#include <stdbool.h>

void sensors_init(void);
/* Distance in cm, or NO_ECHO. */
int ultrasonic_read_cm(int trig_pin, int echo_pin);
/* Returns false if the DHT11 did not answer or the checksum is wrong. */
bool dht11_read(float *temp_c, int *humidity);
/* Raw light level 0..4095 (higher = brighter), or -1 on error. */
int light_read_raw(void);
