#include <stdio.h>
#include <stdlib.h>
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "app.h"
#include "bmp280.h"

extern I2C_HandleTypeDef  hi2c1;   /* created by CubeMX in main.c */
extern UART_HandleTypeDef huart2;

#define BMP280_ADDR      (0x76 << 1)   /* use 0x77 if SDO is tied high */
#define REG_CALIB        0x88
#define REG_ID           0xD0
#define REG_CTRL_MEAS    0xF4
#define REG_CONFIG       0xF5
#define REG_DATA         0xF7
#define BMP280_CHIP_ID   0x58
#define I2C_TIMEOUT_MS   100
#define DEBOUNCE_MS      200

typedef struct {
    int      ok;          /* 0 means the sensor could not be read */
    int32_t  temp_c100;   /* 0.01 degC */
    uint32_t press_pa;
} reading_t;

static QueueHandle_t readings;
static TaskHandle_t  logger_handle;
static volatile int  logging_enabled = 1;

static int reg_read(uint8_t reg, uint8_t *buf, uint16_t len)
{
    return HAL_I2C_Mem_Read(&hi2c1, BMP280_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                            buf, len, I2C_TIMEOUT_MS) == HAL_OK;
}

static int reg_write(uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(&hi2c1, BMP280_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             &value, 1, I2C_TIMEOUT_MS) == HAL_OK;
}

static int sensor_init(bmp280_calib_t *calib)
{
    uint8_t id = 0, raw[24];

    if (!reg_read(REG_ID, &id, 1) || id != BMP280_CHIP_ID) return 0;
    if (!reg_read(REG_CALIB, raw, sizeof raw)) return 0;
    bmp280_parse_calib(raw, calib);
    /* 1000 ms standby, then oversampling x1 in normal mode */
    return reg_write(REG_CONFIG, 0xA0) && reg_write(REG_CTRL_MEAS, 0x27);
}

static void sensor_task(void *arg)
{
    bmp280_calib_t calib;
    int ready = 0;
    TickType_t last_wake = xTaskGetTickCount();
    (void)arg;

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000));

        reading_t r = {0};
        uint8_t d[6];

        if (!ready) {
            ready = sensor_init(&calib);
        } else if (reg_read(REG_DATA, d, sizeof d)) {
            int32_t adc_p = (int32_t)(((uint32_t)d[0] << 12) | ((uint32_t)d[1] << 4) | (d[2] >> 4));
            int32_t adc_t = (int32_t)(((uint32_t)d[3] << 12) | ((uint32_t)d[4] << 4) | (d[5] >> 4));
            int32_t t_fine;

            r.temp_c100 = bmp280_compensate_temp(&calib, adc_t, &t_fine);
            r.press_pa = bmp280_compensate_press(&calib, adc_p, t_fine);
            r.ok = 1;
        } else {
            ready = 0; /* re-initialise on the next cycle */
        }

        xQueueSend(readings, &r, 0); /* drop the sample if the queue is full */
    }
}

static void logger_task(void *arg)
{
    static char line[64]; /* static: DMA reads it after the call returns */
    reading_t r;
    (void)arg;

    for (;;) {
        xQueueReceive(readings, &r, portMAX_DELAY);
        if (!logging_enabled) continue;

        int len;
        if (r.ok) {
            long t = labs((long)r.temp_c100);
            len = snprintf(line, sizeof line, "T=%s%ld.%02ld C  P=%lu Pa\r\n",
                           r.temp_c100 < 0 ? "-" : "", t / 100, t % 100,
                           (unsigned long)r.press_pa);
        } else {
            len = snprintf(line, sizeof line, "Sensor not responding\r\n");
        }

        if (HAL_UART_Transmit_DMA(&huart2, (uint8_t *)line, (uint16_t)len) == HAL_OK) {
            /* sleep until the DMA transfer finishes */
            if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100)) == 0) {
                HAL_UART_AbortTransmit(&huart2);
            }
        }
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart2) {
        BaseType_t woken = pdFALSE;
        vTaskNotifyGiveFromISR(logger_handle, &woken);
        portYIELD_FROM_ISR(woken);
    }
}

/* Blue button (PC13): pause or resume logging. LED on means logging. */
void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    static uint32_t last_press;
    uint32_t now = HAL_GetTick();

    if (pin == GPIO_PIN_13 && now - last_press >= DEBOUNCE_MS) {
        last_press = now;
        logging_enabled = !logging_enabled;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5,
                          logging_enabled ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

void app_start(void)
{
    readings = xQueueCreate(4, sizeof(reading_t));
    configASSERT(readings != NULL);
    configASSERT(xTaskCreate(sensor_task, "sensor", 256, NULL, 2, NULL) == pdPASS);
    configASSERT(xTaskCreate(logger_task, "logger", 384, NULL, 1, &logger_handle) == pdPASS);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
}
