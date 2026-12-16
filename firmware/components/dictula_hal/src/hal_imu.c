#include "hal_imu.h"

#include "hal_pins.h"

#if !HAL_HW_V2
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal_pins.h"
#include "lsm6dsl.h"

static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_dev;

esp_err_t hal_imu_init(void)
{
    if (s_dev) {
        return ESP_OK;
    }
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = HAL_PIN_IMU_SDA,
        .scl_io_num = HAL_PIN_IMU_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = false, /* 4,7k extern bestückt */
    };
    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_bus);
    if (err != ESP_OK) {
        return err;
    }
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = HAL_IMU_I2C_ADDR,
        .scl_speed_hz = 400000,
    };
    err = i2c_master_bus_add_device(s_bus, &dev_cfg, &s_dev);
    if (err == ESP_OK) {
        /* Sensor-Hub-Pins SDx/SCx sind offen: interne Pullups statt floatender Eingänge
         * (REVIEW.md C4). Bleibt über Deep Sleep erhalten, wird bei jedem Start neu gesetzt. */
        err = hal_imu_write(LSM6DSL_REG_MASTER_CONFIG, LSM6DSL_MASTER_PULL_UP_EN);
    }
    return err;
}

esp_err_t hal_imu_read(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, buf, len, 50);
}

esp_err_t hal_imu_write(uint8_t reg, uint8_t val)
{
    uint8_t b[2] = {reg, val};
    return i2c_master_transmit(s_dev, b, sizeof b, 50);
}

/* Register (LSM6DSL-Datenblatt §9, AN5040) */
#define R_CTRL1_XL 0x10
#define R_CTRL2_G 0x11
#define R_CTRL3_C 0x12
#define R_CTRL5_C 0x14
#define R_CTRL6_C 0x15
#define R_WAKE_UP_SRC 0x1B
#define R_TAP_CFG 0x58
#define R_WAKE_UP_THS 0x5B
#define R_WAKE_UP_DUR 0x5C
#define R_MD1_CFG 0x5E

esp_err_t hal_imu_power_down(void)
{
    esp_err_t err = hal_imu_write(R_MD1_CFG, 0x00);
    if (err == ESP_OK) {
        err = hal_imu_write(R_CTRL1_XL, 0x00);
    }
    if (err == ESP_OK) {
        err = hal_imu_write(R_CTRL2_G, 0x00);
    }
    return err;
}

esp_err_t hal_imu_wake_config(uint8_t wk_ths, uint8_t wake_dur)
{
    gpio_config_t g = {.pin_bit_mask = 1ULL << HAL_PIN_IMU_INT1, .mode = GPIO_MODE_INPUT};
    gpio_config(&g);
    const uint8_t seq[][2] = {
        {R_MD1_CFG, 0x00}, /* erst am Ende auf INT1 legen */
        {R_CTRL3_C, 0x44}, /* BDU, IF_INC, INT aktiv HIGH, Push-Pull */
        {R_CTRL2_G, 0x00}, /* Gyro aus */
        {R_CTRL6_C, 0x10}, /* XL_HM_MODE: Low-Power */
        {R_WAKE_UP_DUR, wake_dur}, {R_WAKE_UP_THS, (uint8_t)(wk_ths & 0x3F)},
        {R_TAP_CFG, 0x81},  /* Interrupts an, Slope-Filter, Latch */
        {R_CTRL1_XL, 0x70}, /* 833 Hz kurz: kein falscher erster Interrupt */
    };
    for (size_t i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        esp_err_t err = hal_imu_write(seq[i][0], seq[i][1]);
        if (err != ESP_OK) {
            return err;
        }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
    esp_err_t err = hal_imu_write(R_CTRL1_XL, 0x10); /* 12,5 Hz Low-Power, ±2 g */
    bool wu;
    if (err == ESP_OK) {
        err = hal_imu_wake_ack(&wu);
    }
    if (err == ESP_OK) {
        err = hal_imu_write(R_MD1_CFG, 0x20); /* INT1_WU */
    }
    return err;
}

esp_err_t hal_imu_wake_ack(bool *wu)
{
    uint8_t v = 0;
    esp_err_t err = hal_imu_read(R_WAKE_UP_SRC, &v, 1);
    *wu = err == ESP_OK && (v & 0x08);
    return err;
}

bool hal_imu_int1(void)
{
    return gpio_get_level(HAL_PIN_IMU_INT1) == 1;
}

esp_err_t hal_imu_selftest(bool on)
{
    return hal_imu_write(R_CTRL5_C, on ? 0x01 : 0x00); /* ST_XL positiv */
}

#else
/* Hardware V2 hat keine IMU (Task_35): alle Aufrufe melden ESP_ERR_NOT_SUPPORTED. */
esp_err_t hal_imu_init(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_imu_read(uint8_t reg, uint8_t *buf, size_t len)
{
    (void)reg;
    (void)buf;
    (void)len;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_imu_write(uint8_t reg, uint8_t val)
{
    (void)reg;
    (void)val;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_imu_power_down(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_imu_wake_config(uint8_t wk_ths, uint8_t wake_dur)
{
    (void)wk_ths;
    (void)wake_dur;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_imu_wake_ack(bool *wu)
{
    *wu = false;
    return ESP_ERR_NOT_SUPPORTED;
}

bool hal_imu_int1(void)
{
    return false;
}

esp_err_t hal_imu_selftest(bool on)
{
    (void)on;
    return ESP_ERR_NOT_SUPPORTED;
}
#endif
