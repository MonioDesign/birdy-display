/* Birdy Display: a desk screen for what Birdy has heard. */
#include "devconsole.h"
#include "display.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "orientation.h"
#include "ui/screens.h"

static const char *TAG = "birdy";

#define BRIGHTNESS_DEFAULT 70 /* percent; kind to the AMOLED */

void app_main(void)
{
    /* Read which way up it is first, so the first frame is already the right way round. */
    lv_display_rotation_t rotation = orientation_init();
    ESP_ERROR_CHECK(display_start(rotation));

    lv_lock();
    screens_show(SCREEN_JUST_HEARD);
    lv_unlock();

    vTaskDelay(pdMS_TO_TICKS(200)); /* let the first frame reach the panel before lighting it */
    display_set_brightness(BRIGHTNESS_DEFAULT);
    ESP_LOGI(TAG, "Showing the first screen at %d degrees", rotation * 90);

    orientation_start();
    devconsole_start();
}
