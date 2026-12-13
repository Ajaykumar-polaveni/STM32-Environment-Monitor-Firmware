/* Compensation formulas follow the Bosch BMP280 datasheet. No HAL calls here,
 * so this file can be unit tested on a PC. */
#include "bmp280.h"

static uint16_t u16le(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static int16_t  s16le(const uint8_t *p) { return (int16_t)u16le(p); }

void bmp280_parse_calib(const uint8_t raw[24], bmp280_calib_t *c)
{
    c->t1 = u16le(&raw[0]);  c->t2 = s16le(&raw[2]);  c->t3 = s16le(&raw[4]);
    c->p1 = u16le(&raw[6]);  c->p2 = s16le(&raw[8]);  c->p3 = s16le(&raw[10]);
    c->p4 = s16le(&raw[12]); c->p5 = s16le(&raw[14]); c->p6 = s16le(&raw[16]);
    c->p7 = s16le(&raw[18]); c->p8 = s16le(&raw[20]); c->p9 = s16le(&raw[22]);
}

int32_t bmp280_compensate_temp(const bmp280_calib_t *c, int32_t adc_t, int32_t *t_fine)
{
    int32_t var1 = (((adc_t >> 3) - ((int32_t)c->t1 << 1)) * (int32_t)c->t2) >> 11;
    int32_t d = (adc_t >> 4) - (int32_t)c->t1;
    int32_t var2 = (((d * d) >> 12) * (int32_t)c->t3) >> 14;

    *t_fine = var1 + var2;
    return (*t_fine * 5 + 128) >> 8;
}

uint32_t bmp280_compensate_press(const bmp280_calib_t *c, int32_t adc_p, int32_t t_fine)
{
    int64_t var1 = (int64_t)t_fine - 128000;
    int64_t var2 = var1 * var1 * (int64_t)c->p6;
    var2 += (var1 * (int64_t)c->p5) * 131072;
    var2 += (int64_t)c->p4 * 34359738368LL;
    var1 = ((var1 * var1 * (int64_t)c->p3) >> 8) + (var1 * (int64_t)c->p2) * 4096;
    var1 = ((((int64_t)1 << 47) + var1) * (int64_t)c->p1) >> 33;
    if (var1 == 0) {
        return 0; /* avoid division by zero */
    }

    int64_t p = 1048576 - adc_p;
    p = ((p * 2147483648LL - var2) * 3125) / var1;
    var1 = ((int64_t)c->p9 * (p >> 13) * (p >> 13)) >> 25;
    var2 = ((int64_t)c->p8 * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (int64_t)c->p7 * 16;
    return (uint32_t)(p >> 8); /* Q24.8 to Pa */
}
