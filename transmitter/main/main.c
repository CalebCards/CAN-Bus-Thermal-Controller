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
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include <math.h>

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
    .bit_timing.bitrate = 250000,  // 250 kbps bitrate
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
    adc_cali_line_fitting_config_t cali_config = {
    .unit_id = ADC_UNIT_1,
    .atten = ADC_ATTEN_DB_6,
    .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_cali_handle_t cali_handle;
    ESP_ERROR_CHECK(adc_cali_create_scheme_line_fitting(&cali_config, &cali_handle));
    while (true) {
        float ntc_resistance;
        int calibrated_voltage;
        float temp;
        int16_t encoded_temp;
        ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, ADC_CHANNEL_0, &reading));
        ESP_ERROR_CHECK(adc_cali_raw_to_voltage(cali_handle, reading, &calibrated_voltage));
        if(reading <= 4050 && reading > 50 && calibrated_voltage > 0)
        {
           ntc_resistance = 10000*((3130/(double)calibrated_voltage)-1); 
           temp = 1/((1/298.15)+((1/(double)3950)*logf(ntc_resistance/10000))) - 273.15;
           encoded_temp = roundf(temp*100);
           printf("Temperature: %.2fC\n", temp);
           printf("Encoded Temperature: %d\n", encoded_temp);
        }
        else
        {
            ntc_resistance = 0;
            encoded_temp = INT16_MIN;
            printf("Electrical Error!\n Check for a short or disconnect");
        }
        uint16_t temp_bits = encoded_temp;
        uint8_t high_byte = temp_bits >> 8;
        uint8_t low_byte = temp_bits & 0x00FF;
        printf("Voltage Calibrated: %dmV\n", calibrated_voltage);
        printf("NTC Resistance: %.2f ohms\n", ntc_resistance);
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
