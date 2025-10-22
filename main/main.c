#include "wifi_module.h"
#include "esp_log.h"
#include "http_module.h"
#include "lcd_i2c.h"

#include <stdio.h>
#include <stdlib.h>

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "Initializing LCD over I2C...");
    ESP_ERROR_CHECK(lcd_i2c_init(I2C_NUM_0, GPIO_NUM_9, GPIO_NUM_10, 100000, 0x27));
    ESP_ERROR_CHECK(lcd_i2c_write_text(0, 0, "halloooo bro   "));
    ESP_ERROR_CHECK(lcd_i2c_write_text(1, 0, "Connecting...  "));

    ESP_LOGI(TAG, "Starting Wi-Fi connection...");
    if (wifi_init_sta("HUAWEI-2.4G-NEj8", "bzAUAf8q") == ESP_OK) {
        ESP_LOGI(TAG, "Wi-Fi connected");
        ESP_ERROR_CHECK(lcd_i2c_write_text(1, 0, "WiFi connected "));

        if (!test_ping_google()) {
            ESP_LOGW(TAG, "Ping request could not start");
            ESP_ERROR_CHECK(lcd_i2c_write_text(1, 0, "Ping failed    "));
        } else {
            ESP_ERROR_CHECK(lcd_i2c_write_text(1, 0, "Ping running   "));
        }

        char *hasil = http_get_text("https://remote.ariansaputra.com");
        if (hasil) {
            ESP_LOGI(TAG, "HTTP response:\n%s", hasil);
            ESP_ERROR_CHECK(lcd_i2c_write_text(1, 0, "HTTP OK        "));
            free(hasil);
        } else {
            ESP_LOGW(TAG, "HTTP GET returned NULL");
            ESP_ERROR_CHECK(lcd_i2c_write_text(1, 0, "HTTP failed    "));
        }
    } else {
        ESP_LOGE(TAG, "Wi-Fi connection failed");
        ESP_ERROR_CHECK(lcd_i2c_write_text(1, 0, "WiFi failed    "));
    }
}
