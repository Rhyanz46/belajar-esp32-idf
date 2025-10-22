#include "lcd_i2c.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"

#define LCD_TAG "lcd_i2c"

#define LCD_BACKLIGHT 0x08
#define LCD_ENABLE    0x04
#define LCD_RW        0x02
#define LCD_RS        0x01

#define LCD_BUS_TIMEOUT_MS 100

static i2c_master_bus_handle_t s_i2c_bus;
static i2c_master_dev_handle_t s_lcd_device;
static bool s_lcd_ready;

static esp_err_t lcd_write_raw(uint8_t data)
{
    return i2c_master_transmit(s_lcd_device, &data, 1, LCD_BUS_TIMEOUT_MS);
}

static esp_err_t lcd_pulse_enable(uint8_t data)
{
    ESP_RETURN_ON_ERROR(lcd_write_raw(data | LCD_ENABLE), LCD_TAG, "set EN");
    esp_rom_delay_us(1);
    ESP_RETURN_ON_ERROR(lcd_write_raw(data & ~LCD_ENABLE), LCD_TAG, "clr EN");
    esp_rom_delay_us(50);
    return ESP_OK;
}

static esp_err_t lcd_send_nibble(uint8_t nibble, bool is_data)
{
    uint8_t data = LCD_BACKLIGHT | ((nibble & 0x0F) << 4);
    if (is_data) {
        data |= LCD_RS;
    }
    ESP_RETURN_ON_ERROR(lcd_write_raw(data), LCD_TAG, "nibble");
    return lcd_pulse_enable(data);
}

static esp_err_t lcd_send_byte(uint8_t value, bool is_data)
{
    ESP_RETURN_ON_ERROR(lcd_send_nibble(value >> 4, is_data), LCD_TAG, "high");
    ESP_RETURN_ON_ERROR(lcd_send_nibble(value & 0x0F, is_data), LCD_TAG, "low");
    vTaskDelay(pdMS_TO_TICKS(2));
    return ESP_OK;
}

static esp_err_t lcd_send_command(uint8_t command)
{
    return lcd_send_byte(command, false);
}

static esp_err_t lcd_send_data(uint8_t data)
{
    return lcd_send_byte(data, true);
}

static esp_err_t lcd_initialize_controller(void)
{
    vTaskDelay(pdMS_TO_TICKS(50));

    ESP_RETURN_ON_ERROR(lcd_send_nibble(0x03, false), LCD_TAG, "init step1");
    vTaskDelay(pdMS_TO_TICKS(5));
    ESP_RETURN_ON_ERROR(lcd_send_nibble(0x03, false), LCD_TAG, "init step2");
    esp_rom_delay_us(150);
    ESP_RETURN_ON_ERROR(lcd_send_nibble(0x03, false), LCD_TAG, "init step3");
    vTaskDelay(pdMS_TO_TICKS(5));
    ESP_RETURN_ON_ERROR(lcd_send_nibble(0x02, false), LCD_TAG, "init 4bit");

    ESP_RETURN_ON_ERROR(lcd_send_command(0x28), LCD_TAG, "function set");   // 4-bit, 2 line, 5x8 font
    ESP_RETURN_ON_ERROR(lcd_send_command(0x0C), LCD_TAG, "display on");     // display on, cursor off
    ESP_RETURN_ON_ERROR(lcd_send_command(0x06), LCD_TAG, "entry mode");     // increment, no shift
    ESP_RETURN_ON_ERROR(lcd_send_command(0x01), LCD_TAG, "clear");
    vTaskDelay(pdMS_TO_TICKS(3));

    return ESP_OK;
}

static uint8_t lcd_row_address(uint8_t row)
{
    static const uint8_t row_offsets[] = { 0x00, 0x40, 0x14, 0x54 };
    if (row < sizeof(row_offsets)) {
        return row_offsets[row];
    }
    return row_offsets[0];
}

esp_err_t lcd_i2c_init(i2c_port_num_t i2c_port, gpio_num_t sda_pin, gpio_num_t scl_pin, uint32_t clk_speed_hz, uint8_t i2c_address)
{
    if (s_lcd_ready) {
        return ESP_OK;
    }

    i2c_master_bus_config_t bus_config = {
        .i2c_port = i2c_port,
        .sda_io_num = sda_pin,
        .scl_io_num = scl_pin,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags = {
            .enable_internal_pullup = true,
        },
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &s_i2c_bus), LCD_TAG, "create bus");

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = i2c_address,
        .scl_speed_hz = clk_speed_hz,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(s_i2c_bus, &dev_config, &s_lcd_device), LCD_TAG, "add device");

    ESP_RETURN_ON_ERROR(lcd_initialize_controller(), LCD_TAG, "lcd init");
    s_lcd_ready = true;

    return ESP_OK;
}

esp_err_t lcd_i2c_write_text(uint8_t row, uint8_t column, const char *text)
{
    ESP_RETURN_ON_FALSE(s_lcd_ready, ESP_ERR_INVALID_STATE, LCD_TAG, "LCD not initialized");
    ESP_RETURN_ON_FALSE(text != NULL, ESP_ERR_INVALID_ARG, LCD_TAG, "Text is NULL");

    if (column >= 16) {
        column = 15;
    }

    uint8_t address = 0x80 | (lcd_row_address(row) + column);
    ESP_RETURN_ON_ERROR(lcd_send_command(address), LCD_TAG, "set cursor");

    size_t max_chars = 16 - column;
    for (size_t i = 0; i < max_chars && text[i] != '\0'; ++i) {
        ESP_RETURN_ON_ERROR(lcd_send_data((uint8_t) text[i]), LCD_TAG, "write char");
    }

    return ESP_OK;
}
