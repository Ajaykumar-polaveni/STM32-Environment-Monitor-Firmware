/* Runs on a PC using the worked example from the BMP280 datasheet. */
#include <assert.h>
#include <stdio.h>
#include "bmp280.h"

int main(void)
{
    bmp280_calib_t c = { 27504, 26435, -1000, 36477, -10685, 3024,
                         2855, 140, -7, 15500, -14600, 6000 };
    int32_t t_fine;

    assert(bmp280_compensate_temp(&c, 519888, &t_fine) == 2508); /* 25.08 C */
    assert(t_fine == 128422);
    assert(bmp280_compensate_press(&c, 415148, t_fine) == 100653); /* Pa */

    c.p1 = 0;
    assert(bmp280_compensate_press(&c, 415148, t_fine) == 0);

    puts("All tests passed");
    return 0;
}
