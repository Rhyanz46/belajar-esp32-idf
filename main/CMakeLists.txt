idf_component_register(SRCS "main.c" "wifi_module.c" "http_module.c" "led_module.c" "lcd_i2c.c"
                    PRIV_REQUIRES spi_flash esp-tls 
                    REQUIRES esp_wifi esp_netif nvs_flash lwip esp_http_client esp_driver_i2c driver
                    INCLUDE_DIRS "")
