set(serial esp_driver_uart)
if(IDF_TARGET STREQUAL "esp32s3")
    list(APPEND serial esp_driver_usb_serial_jtag)
endif()
idf_component_register(
    SRCS "switch_wake.c"
    PRIV_REQUIRES bt nvs_flash esp_timer ${serial}
)
