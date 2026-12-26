/*
 * SPDX-FileCopyrightText: 2010-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"

void app_main(void)
{
    int reading;
    adc_oneshot_unit_handle_t adc1_handle;
    adc_oneshot_unit_init_cfg_t init_config1 = {
    .unit_id = ADC_UNIT_1,
    .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    twai_node_handle_t node_hdl = NULL;
    twai_onchip_node_config_t node_config = {
    .io_cfg.tx = 32,             // TWAI TX GPIO pin
    .io_cfg.rx = 33,             // TWAI RX GPIO pin
    .bit_timing.bitrate = 200000,  // 200 kbps bitrate
    .tx_queue_depth = 5,     // Transmit queue depth set to 5
    .io_cfg.quanta_clk_out = -1,
    .io_cfg.bus_off_indicator = -1,
    };
    // Create a new TWAI controller driver instance
    ESP_ERROR_CHECK(twai_new_node_onchip(&node_config, &node_hdl));
    // Start the TWAI controller
    ESP_ERROR_CHECK(twai_node_enable(node_hdl));
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));
    adc_oneshot_chan_cfg_t config = {
    .bitwidth = ADC_BITWIDTH_DEFAULT,
    .atten = ADC_ATTEN_DB_6,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL_0, &config));
    while (true) {
        ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, ADC_CHANNEL_0, &reading));
        uint8_t high_byte = reading >> 8;
        uint8_t low_byte = reading & 0x00FF;
        printf("ADC raw: %d\n", reading);
        printf("High Byte: %02X\n", high_byte);
        printf("Low Byte: %02X\n", low_byte);
        uint8_t send_buff[2] = {high_byte,low_byte};
        twai_frame_t tx_msg = {
        .header.id = 0x1,           // Message ID
        .header.ide = false,         // Use 11 bit format
        .buffer = send_buff,        // Pointer to data to transmit
        .buffer_len = sizeof(send_buff),  // Length of data to transmit
        };
        ESP_ERROR_CHECK(twai_node_transmit(node_hdl, &tx_msg, 0));  // Timeout = 0: returns immediately if queue is full
        ESP_ERROR_CHECK(twai_node_transmit_wait_all_done(node_hdl, -1));  // Wait for transmission to finish
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
