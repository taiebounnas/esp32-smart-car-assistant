#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "net.h"
#include "state.h"

static const char *TAG = "net";
extern const char index_html_start[] asm("_binary_index_html_start");

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        portENTER_CRITICAL(&car_mux);
        car.ip[0] = '\0';
        portEXIT_CRITICAL(&car_mux);
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        char ip[16];
        snprintf(ip, sizeof(ip), IPSTR, IP2STR(&e->ip_info.ip));
        portENTER_CRITICAL(&car_mux);
        memcpy(car.ip, ip, sizeof(car.ip));
        portEXIT_CRITICAL(&car_mux);
        ESP_LOGI(TAG, "Dashboard: http://%s", ip);
    }
}

static esp_err_t page_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, index_html_start, HTTPD_RESP_USE_STRLEN);
}

/* JSON has no "missing number", so invalid readings are sent as null */
static void add_number(cJSON *o, const char *key, bool valid, double value)
{
    if (valid) cJSON_AddNumberToObject(o, key, value);
    else cJSON_AddNullToObject(o, key);
}

static esp_err_t api_handler(httpd_req_t *req)
{
    const car_state_t s = state_get();
    cJSON *o = cJSON_CreateObject();
    if (!o) return httpd_resp_send_500(req);

    cJSON_AddBoolToObject(o, "park", s.park_on);
    cJSON_AddBoolToObject(o, "lights", s.lights_on);
    add_number(o, "front", s.park_on && s.front_cm >= 0, s.front_cm);
    add_number(o, "rear", s.park_on && s.rear_cm >= 0, s.rear_cm);
    add_number(o, "inside", s.inside_ok, s.inside_c);
    add_number(o, "humidity", s.inside_ok, s.humidity);
    add_number(o, "outside", s.outside_ok, s.outside_c);

    char *json = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    if (!json) return httpd_resp_send_500(req);
    httpd_resp_set_type(req, "application/json");
    const esp_err_t err = httpd_resp_sendstr(req, json);
    cJSON_free(json);
    return err;
}

static void start_server(void)
{
    httpd_handle_t server = NULL;
    const httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));
    const httpd_uri_t page = { .uri = "/", .method = HTTP_GET, .handler = page_handler };
    const httpd_uri_t api = { .uri = "/api", .method = HTTP_GET, .handler = api_handler };
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &page));
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &api));
}

static bool fetch_outside(float *temp)
{
    static char body[1024];
    const esp_http_client_config_t cfg = {
        .url = "https://api.open-meteo.com/v1/forecast?latitude=" CONFIG_CAR_LATITUDE
               "&longitude=" CONFIG_CAR_LONGITUDE "&current=temperature_2m",
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 8000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) return false;

    bool ok = false;
    if (esp_http_client_open(client, 0) == ESP_OK
        && esp_http_client_fetch_headers(client) >= 0
        && esp_http_client_get_status_code(client) == 200) {
        const int len = esp_http_client_read_response(client, body, sizeof(body) - 1);
        if (len > 0) {
            body[len] = '\0';
            cJSON *root = cJSON_Parse(body);
            const cJSON *current = cJSON_GetObjectItem(root, "current");
            const cJSON *t = cJSON_GetObjectItem(current, "temperature_2m");
            if (cJSON_IsNumber(t)) {
                *temp = (float)t->valuedouble;
                ok = true;
            }
            cJSON_Delete(root);
        }
    }
    esp_http_client_cleanup(client);
    return ok;
}

static void weather_task(void *arg)
{
    int age_s = 0;            /* time since the last successful update */
    int wait_s = 0;
    for (;;) {
        if (wait_s <= 0 && state_get().ip[0]) {
            float t;
            if (fetch_outside(&t)) {
                STATE_SET(outside_c, t);
                STATE_SET(outside_ok, true);
                age_s = 0;
                wait_s = 600; /* every 10 minutes */
            } else {
                ESP_LOGW(TAG, "Weather request failed, retry in 30 s");
                wait_s = 30;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (wait_s > 0) wait_s--;
        if (++age_s > 3600) STATE_SET(outside_ok, false);  /* too old to show */
    }
}

void net_start(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    wifi_config_t wifi = {
        .sta = { .ssid = CONFIG_CAR_WIFI_SSID, .password = CONFIG_CAR_WIFI_PASSWORD },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi));
    ESP_ERROR_CHECK(esp_wifi_start());

    start_server();
    xTaskCreate(weather_task, "weather", 8192, NULL, 3, NULL);
}
