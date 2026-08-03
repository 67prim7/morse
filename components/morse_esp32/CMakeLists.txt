idf_component_register(
    SRCS "src/adapters/display_adapter.cpp" "src/adapters/stroke_input_adapter.cpp" "src/adapters/wait_adapter.cpp" "src/adapters/mutex_adapter.cpp"
    INCLUDE_DIRS "inc"
    REQUIRES morse_application morse_domain esp_driver_i2c esp_timer
    PRIV_REQUIRES esp_driver_gpio
)
