#pragma once

#include "esp_err.h"

// Fungsi untuk inisialisasi Wi-Fi Station (client)
esp_err_t wifi_init_sta(const char *ssid, const char *password);
