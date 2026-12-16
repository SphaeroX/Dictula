#include "hal_sd.h"

#include "hal_pins.h"

#if HAL_HW_V2
#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdmmc_cmd.h"

static const char *TAG = "hal_sd";

#define SD_OFF_MIN_US 300000 /* Entladung über R25, docs/hardware/v2/README.md */
#define SD_RAMP_MS 20        /* Gate-RC des Lastschalters + Einschwingen */
#define SD_FREQ_KHZ 20000    /* sdspi-Grenze am C6 */

static bool s_on;
static bool s_bus;
static int64_t s_off_us = -SD_OFF_MIN_US;
static sdspi_dev_handle_t s_dev;
static sdmmc_card_t s_card;
static uint32_t s_blocks;

static const int k_lines[] = {HAL_PIN_SD_CS, HAL_PIN_SD_CLK, HAL_PIN_SD_MOSI, HAL_PIN_SD_MISO};

/* Leitungen LOW ohne Pull-ups: keine Rückspeisung in die abgeschaltete Karte. */
static void lines_low(void)
{
    for (size_t i = 0; i < sizeof k_lines / sizeof k_lines[0]; i++) {
        gpio_reset_pin(k_lines[i]);
        gpio_set_pull_mode(k_lines[i], GPIO_FLOATING);
        gpio_set_direction(k_lines[i], GPIO_MODE_OUTPUT);
        gpio_set_level(k_lines[i], 0);
    }
}

static void release(void)
{
    if (s_dev) {
        sdspi_host_remove_device(s_dev);
        s_dev = 0;
    }
    sdspi_host_deinit();
    if (s_bus) {
        spi_bus_free(SPI2_HOST);
        s_bus = false;
    }
}

void hal_sd_power_off(void)
{
    if (!s_on) {
        return;
    }
    release();
    lines_low();
    gpio_set_level(HAL_PIN_SD_PWR_EN, 1);
    s_on = false;
    s_off_us = esp_timer_get_time();
}

esp_err_t hal_sd_power_on(void)
{
    if (s_on) {
        return ESP_OK;
    }
    int64_t wait = s_off_us + SD_OFF_MIN_US - esp_timer_get_time();
    if (wait > 0) {
        vTaskDelay(pdMS_TO_TICKS(wait / 1000 + 1));
    }
    gpio_config_t pc = {.pin_bit_mask = 1ull << HAL_PIN_SD_PWR_EN, .mode = GPIO_MODE_OUTPUT};
    gpio_config(&pc);
    lines_low();
    gpio_set_level(HAL_PIN_SD_PWR_EN, 0);
    vTaskDelay(pdMS_TO_TICKS(SD_RAMP_MS));

    spi_bus_config_t bus = {
        .mosi_io_num = HAL_PIN_SD_MOSI,
        .miso_io_num = HAL_PIN_SD_MISO,
        .sclk_io_num = HAL_PIN_SD_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 8 * 512 + 64,
    };
    esp_err_t err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err == ESP_OK) {
        s_bus = true;
        err = sdspi_host_init();
    }
    if (err == ESP_OK) {
        sdspi_device_config_t dc = SDSPI_DEVICE_CONFIG_DEFAULT();
        dc.gpio_cs = HAL_PIN_SD_CS;
        dc.host_id = SPI2_HOST;
        err = sdspi_host_init_device(&dc, &s_dev);
    }
    if (err == ESP_OK) {
        sdmmc_host_t host = SDSPI_HOST_DEFAULT();
        host.slot = s_dev;
        host.max_freq_khz = SD_FREQ_KHZ;
        err = sdmmc_card_init(&host, &s_card);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SD-NAND startet nicht: %s", esp_err_to_name(err));
        s_on = true; /* damit power_off aufräumt */
        hal_sd_power_off();
        return err;
    }
    s_on = true;
    s_blocks = (uint32_t)s_card.csd.capacity;
    ESP_LOGI(TAG, "SD-NAND an: %lu Blöcke", (unsigned long)s_blocks);
    return ESP_OK;
}

bool hal_sd_is_on(void)
{
    return s_on;
}

uint32_t hal_sd_blocks(void)
{
    return s_blocks;
}

esp_err_t hal_sd_read(uint32_t lba, void *buf, uint32_t nblocks)
{
    esp_err_t err = hal_sd_power_on();
    return err == ESP_OK ? sdmmc_read_sectors(&s_card, buf, lba, nblocks) : err;
}

esp_err_t hal_sd_write(uint32_t lba, const void *buf, uint32_t nblocks)
{
    esp_err_t err = hal_sd_power_on();
    return err == ESP_OK ? sdmmc_write_sectors(&s_card, buf, lba, nblocks) : err;
}

#else /* Hardware V1: kein SD-NAND */

esp_err_t hal_sd_power_on(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

void hal_sd_power_off(void) {}

bool hal_sd_is_on(void)
{
    return false;
}

uint32_t hal_sd_blocks(void)
{
    return 0;
}

esp_err_t hal_sd_read(uint32_t lba, void *buf, uint32_t nblocks)
{
    (void)lba;
    (void)buf;
    (void)nblocks;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_sd_write(uint32_t lba, const void *buf, uint32_t nblocks)
{
    (void)lba;
    (void)buf;
    (void)nblocks;
    return ESP_ERR_NOT_SUPPORTED;
}

#endif
