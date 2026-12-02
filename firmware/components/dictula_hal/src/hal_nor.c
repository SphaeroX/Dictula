#include "hal_nor.h"

#include <string.h>

#include "driver/spi_master.h"
#include "hal_pins.h"

static spi_device_handle_t s_dev;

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
        .max_transfer_sz = 4096 + 8,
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
    return spi_bus_add_device(SPI2_HOST, &dev, &s_dev);
}

esp_err_t hal_nor_read_jedec(uint8_t id[3])
{
    uint8_t tx[4] = {0x9F, 0, 0, 0};
    uint8_t rx[4] = {0};
    spi_transaction_t t = {.length = 32, .tx_buffer = tx, .rx_buffer = rx};
    esp_err_t err = spi_device_polling_transmit(s_dev, &t);
    memcpy(id, &rx[1], 3);
    return err;
}
