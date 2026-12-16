#include "hal_nor.h"

#include "hal_pins.h"

#if !HAL_HW_V2
#include <string.h>

#include "driver/spi_master.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal_pins.h"

#define CMD_WREN 0x06
#define CMD_RDSR1 0x05
#define CMD_READ 0x03
#define CMD_PP 0x02
#define CMD_SE 0x20
#define CMD_JEDEC 0x9F
#define CMD_PD 0xB9
#define CMD_RPD 0xAB
#define CHUNK 256u

static spi_device_handle_t s_dev;
static uint8_t s_tx[4 + CHUNK];
static uint8_t s_rx[4 + CHUNK];

esp_err_t hal_nor_init(void)
{
    if (s_dev) {
        return ESP_OK;
    }
    spi_bus_config_t bus = {
        .mosi_io_num = HAL_PIN_NOR_MOSI,
        .miso_io_num = HAL_PIN_NOR_MISO,
        .sclk_io_num = HAL_PIN_NOR_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4 + CHUNK,
    };
    esp_err_t err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        return err;
    }
    spi_device_interface_config_t dev = {
        .clock_speed_hz = 20 * 1000 * 1000,
        .mode = 0,
        .spics_io_num = HAL_PIN_NOR_CS,
        .queue_size = 2,
    };
    err = spi_bus_add_device(SPI2_HOST, &dev, &s_dev);
    if (err == ESP_OK) {
        err = hal_nor_power_up(); /* falls er noch im Deep Power-Down steckt */
    }
    return err;
}

static esp_err_t xfer(size_t len)
{
    spi_transaction_t t = {.length = len * 8, .tx_buffer = s_tx, .rx_buffer = s_rx};
    return spi_device_polling_transmit(s_dev, &t);
}

static esp_err_t cmd1(uint8_t c)
{
    s_tx[0] = c;
    return xfer(1);
}

static esp_err_t wait_ready(uint32_t timeout_ms, bool yield)
{
    int64_t waited_us = 0;
    for (;;) {
        s_tx[0] = CMD_RDSR1;
        s_tx[1] = 0;
        esp_err_t err = xfer(2);
        if (err != ESP_OK) {
            return err;
        }
        if (!(s_rx[1] & 0x01)) {
            return ESP_OK;
        }
        if (waited_us > (int64_t)timeout_ms * 1000) {
            return ESP_ERR_TIMEOUT;
        }
        if (yield) {
            vTaskDelay(1);
            waited_us += portTICK_PERIOD_MS * 1000;
        } else {
            esp_rom_delay_us(50);
            waited_us += 50;
        }
    }
}

static void put_addr(uint8_t c, uint32_t a)
{
    s_tx[0] = c;
    s_tx[1] = (uint8_t)(a >> 16);
    s_tx[2] = (uint8_t)(a >> 8);
    s_tx[3] = (uint8_t)a;
}

esp_err_t hal_nor_read_jedec(uint8_t id[3])
{
    memset(s_tx, 0, 4);
    s_tx[0] = CMD_JEDEC;
    esp_err_t err = xfer(4);
    memcpy(id, &s_rx[1], 3);
    return err;
}

esp_err_t hal_nor_read(uint32_t addr, void *buf, size_t n)
{
    uint8_t *out = buf;
    while (n > 0) {
        size_t k = n < CHUNK ? n : CHUNK;
        put_addr(CMD_READ, addr);
        memset(&s_tx[4], 0, k);
        esp_err_t err = xfer(4 + k);
        if (err != ESP_OK) {
            return err;
        }
        memcpy(out, &s_rx[4], k);
        out += k;
        addr += k;
        n -= k;
    }
    return ESP_OK;
}

esp_err_t hal_nor_program(uint32_t addr, const void *buf, size_t n)
{
    if (n == 0 || n > HAL_NOR_PAGE || (addr / HAL_NOR_PAGE) != ((addr + n - 1) / HAL_NOR_PAGE)) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = cmd1(CMD_WREN);
    if (err != ESP_OK) {
        return err;
    }
    put_addr(CMD_PP, addr);
    memcpy(&s_tx[4], buf, n);
    err = xfer(4 + n);
    if (err != ESP_OK) {
        return err;
    }
    return wait_ready(10, false); /* tPP max 3 ms */
}

esp_err_t hal_nor_erase_sector(uint32_t addr)
{
    esp_err_t err = cmd1(CMD_WREN);
    if (err != ESP_OK) {
        return err;
    }
    put_addr(CMD_SE, addr);
    err = xfer(4);
    if (err != ESP_OK) {
        return err;
    }
    return wait_ready(1000, true); /* tSE max 400 ms */
}

esp_err_t hal_nor_power_down(void)
{
    return cmd1(CMD_PD);
}

esp_err_t hal_nor_power_up(void)
{
    esp_err_t err = cmd1(CMD_RPD);
    esp_rom_delay_us(5); /* tRES1 max 3 µs */
    return err;
}

#else
/* Hardware V2 hat kein NOR: Aufnahmespeicher auf SD-NAND folgt in Task_36. */
esp_err_t hal_nor_init(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_nor_read_jedec(uint8_t id[3])
{
    id[0] = id[1] = id[2] = 0;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_nor_read(uint32_t addr, void *buf, size_t n)
{
    (void)addr;
    (void)buf;
    (void)n;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_nor_program(uint32_t addr, const void *buf, size_t n)
{
    (void)addr;
    (void)buf;
    (void)n;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_nor_erase_sector(uint32_t addr)
{
    (void)addr;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_nor_power_down(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hal_nor_power_up(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}
#endif
