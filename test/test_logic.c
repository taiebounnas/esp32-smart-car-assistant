/* Run on a PC: gcc -I../main test_logic.c ../main/logic.c -o test_logic && ./test_logic */
#include <assert.h>
#include <stdio.h>
#include "logic.h"

int main(void)
{
    assert(closest_cm(NO_ECHO, NO_ECHO) == NO_ECHO);
    assert(closest_cm(NO_ECHO, 40) == 40);
    assert(closest_cm(40, NO_ECHO) == 40);
    assert(closest_cm(80, 25) == 25);

    assert(zone_for(NO_ECHO) == ZONE_SAFE);
    assert(zone_for(101) == ZONE_SAFE);
    assert(zone_for(100) == ZONE_CLOSE);
    assert(zone_for(31) == ZONE_CLOSE);
    assert(zone_for(30) == ZONE_VERY_CLOSE);

    assert(beep_period_ms(NO_ECHO) == 0);
    assert(beep_period_ms(101) == 0);
    assert(beep_period_ms(100) == 600);
    assert(beep_period_ms(31) == 156);
    assert(beep_period_ms(30) == 120);
    assert(beep_period_ms(10) == 1);

    assert(is_dark(1000, 1200, false));
    assert(!is_dark(1300, 1200, false));
    assert(is_dark(1300, 1200, true));
    assert(!is_dark(1400, 1200, true));

    puts("All tests passed");
    return 0;
}
