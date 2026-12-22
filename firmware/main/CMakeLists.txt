file(GLOB UI_SRCS ui/*.c ui/generated/*.c ui/generated/fonts/*.c)

idf_component_register(
    SRCS main.c display.c orientation.c devconsole.c settings.c net.c birdy.c night.c audio.c ${UI_SRCS}
    INCLUDE_DIRS . ui ui/generated
    REQUIRES esp_lcd esp_driver_i2c esp_timer console mbedtls nvs_flash esp_wifi esp_netif esp_event
             esp_http_client json fatfs esp_driver_i2s esp_app_format
    # Sample photos for the screens until they come from Birdy (credits in sample/CREDITS.md)
    EMBED_FILES sample/redwing.jpg sample/robin.jpg sample/blue_tit.jpg sample/wren.jpg
                sample/blackbird.jpg sample/great_tit.jpg
)
