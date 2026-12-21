file(GLOB UI_SRCS ui/*.c ui/generated/*.c ui/generated/fonts/*.c)

idf_component_register(
    SRCS main.c display.c orientation.c devconsole.c ${UI_SRCS}
    INCLUDE_DIRS . ui ui/generated
    REQUIRES esp_lcd esp_driver_i2c esp_timer console mbedtls
)
