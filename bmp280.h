#ifndef BMP280_H
#define BMP280_H

#include <stdint.h>

/* Factory calibration values stored inside the sensor (registers 0x88..0x9F). */
typedef struct {
    uint16_t t1;
    int16_t  t2, t3;
    uint16_t p1;
    int16_t  p2, p3, p4, p5, p6, p7, p8, p9;
} bmp280_calib_t;

void bmp280_parse_calib(const uint8_t raw[24], bmp280_calib_t *c);

/* Returns temperature in 0.01 degC. t_fine is needed for the pressure calculation. */
int32_t bmp280_compensate_temp(const bmp280_calib_t *c, int32_t adc_t, int32_t *t_fine);

/* Returns pressure in Pa, or 0 if the calibration data is invalid. */
uint32_t bmp280_compensate_press(const bmp280_calib_t *c, int32_t adc_p, int32_t t_fine);

#endif
