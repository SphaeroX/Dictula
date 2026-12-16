file(GLOB HAL_SRCS "${CMAKE_CURRENT_LIST_DIR}/src/*.c")
idf_component_register(SRCS ${HAL_SRCS}
                       INCLUDE_DIRS "include"
                       REQUIRES dictula_core esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_spi esp_driver_ledc esp_adc esp_timer esp_driver_sdspi sdmmc)
