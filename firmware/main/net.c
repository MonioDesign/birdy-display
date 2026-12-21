#include "net.h"

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"

static const char *TAG = "net";

static volatile net_state_t s_state = NET_JOINING;
static char s_address[16];
static esp_timer_handle_t s_retry;
static int s_failures;

static void retry(void *arg)
{
    esp_wifi_connect();
}

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        s_address[0] = '\0';
        net_state_t why = NET_JOINING;
        switch (d->reason) {
        case WIFI_REASON_NO_AP_FOUND:
        case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
        case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
            why = NET_NOT_FOUND;
            break;
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE:
            why = NET_REFUSED;
            break;
        default:
            break;
        }
        /* One failure is often just the router being slow: blame the name or password only when
         * it keeps happening */
        s_state = s_failures >= 2 ? why : NET_JOINING;
        /* Quickly at first, then every half minute: the router may be restarting */
        static const int DELAYS_S[] = {1, 2, 5, 10, 30};
        const int n = sizeof(DELAYS_S) / sizeof(DELAYS_S[0]);
        const int delay = DELAYS_S[s_failures < n ? s_failures : n - 1];
        s_failures++;
        ESP_LOGW(TAG, "Not connected (reason %d); trying again in %d s", d->reason, delay);
        esp_timer_stop(s_retry);
        esp_timer_start_once(s_retry, (uint64_t)delay * 1000000);
    }
}

static void on_ip(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    const ip_event_got_ip_t *e = data;
    snprintf(s_address, sizeof(s_address), IPSTR, IP2STR(&e->ip_info.ip));
    s_failures = 0;
    s_state = NET_CONNECTED;
    ESP_LOGI(TAG, "Connected as %s", s_address);
}

void net_start(const char *ssid, const char *password)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *netif = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(netif, CONFIG_LWIP_LOCAL_HOSTNAME);

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_ip, NULL));
    const esp_timer_create_args_t t = {.callback = retry, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&t, &s_retry));

    wifi_config_t cfg = {0};
    /* Not necessarily ended with a zero: an SSID can be all 32 bytes */
    memcpy(cfg.sta.ssid, ssid, strnlen(ssid, sizeof(cfg.sta.ssid)));
    memcpy(cfg.sta.password, password, strnlen(password, sizeof(cfg.sta.password)));
    cfg.sta.threshold.authmode = password[0] ? WIFI_AUTH_WEP : WIFI_AUTH_OPEN;
    cfg.sta.scan_method = WIFI_ALL_CHANNEL_SCAN; /* the strongest of several access points */
    cfg.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    cfg.sta.pmf_cfg.capable = true;
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM)); /* the settings live in our own NVS keys */
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "Joining \"%s\"", ssid);
}

net_state_t net_state(void)
{
    return s_state;
}

const char *net_address(void)
{
    return s_address;
}
