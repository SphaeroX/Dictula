idf_component_register(SRCS "main.c" "pcm_dump.c" "storage.c" "codec.c" "recorder.c" "sync.c" "power.c" "rtcmem.c" "ble.c" "ota.c" "notes.c"
                       INCLUDE_DIRS "."
                       REQUIRES dictula_core dictula_hal freertos log esp_driver_usb_serial_jtag esp_timer esphome__micro-opus nvs_flash app_update esp_ringbuf esp_pm esp_driver_gpio bt)

# Firmware-Update-Tests (Task_19): -DDICTULA_FW_BUILD=<n> setzt die Build-Nummer,
# -DDICTULA_SELFTEST_FAIL=1 baut ein absichtlich defektes Image (Selbsttest schlägt fehl -> Rollback).
if(DEFINED DICTULA_FW_BUILD)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE FW_BUILD=${DICTULA_FW_BUILD})
endif()
if(DICTULA_SELFTEST_FAIL)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE DICTULA_SELFTEST_FAIL=1)
endif()
