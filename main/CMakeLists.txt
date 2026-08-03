idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "."
    PRIV_REQUIRES morse_application morse_esp32 esp_driver_i2c esp_driver_gpio
)
