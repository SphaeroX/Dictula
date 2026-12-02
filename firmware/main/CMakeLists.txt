idf_component_register(SRCS "main.c" "pcm_dump.c" "storage.c" "codec.c" "recorder.c" "sync.c" "power.c" "rtcmem.c" "ble.c"
                       INCLUDE_DIRS "."
                       REQUIRES dictula_core dictula_hal freertos log esp_driver_usb_serial_jtag esp_timer esphome__micro-opus nvs_flash esp_ringbuf esp_pm esp_driver_gpio bt)
