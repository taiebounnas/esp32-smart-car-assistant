idf_component_register(
    SRCS "main.c" "logic.c" "sensors.c" "oled.c" "net.c"
    INCLUDE_DIRS "."
    EMBED_TXTFILES "index.html"
    PRIV_REQUIRES driver esp_adc esp_timer esp_wifi esp_netif esp_event nvs_flash
                  esp_http_server esp_http_client esp-tls mbedtls json)
