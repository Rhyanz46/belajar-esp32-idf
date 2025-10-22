#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

esp_err_t lcd_i2c_init(i2c_port_num_t i2c_port, gpio_num_t sda_pin, gpio_num_t scl_pin, uint32_t clk_speed_hz, uint8_t i2c_address);
esp_err_t lcd_i2c_write_text(uint8_t row, uint8_t column, const char *text);
