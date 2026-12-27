#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "driver/gpio.h"


static QueueHandle_t RTOS_QUEUE;
static bool twai_rx_cb(twai_node_handle_t handle, const twai_rx_done_event_data_t *edata, void *user_ctx)
{
    uint8_t recv_buff[2];
    twai_frame_t rx_frame = {
        .buffer = recv_buff,
        .buffer_len = sizeof(recv_buff),
    };
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (ESP_OK == twai_node_receive_from_isr(handle, &rx_frame)) {
        if(rx_frame.header.id == 0x01 && rx_frame.header.ide == false && rx_frame.header.dlc == 2 && rx_frame.header.rtr == false)
        {
            uint16_t received_value;
            uint16_t high_byte = recv_buff[0] << 8;
            received_value = high_byte | recv_buff[1];
            xQueueSendFromISR( RTOS_QUEUE, &received_value, &xHigherPriorityTaskWoken);
        }
    }
    return xHigherPriorityTaskWoken;
}
void app_main(void)
{
    RTOS_QUEUE = xQueueCreate(5,sizeof(uint16_t));
    if(RTOS_QUEUE == NULL)
    {
        printf("Queue Null");
        return;
    }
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
    twai_event_callbacks_t user_cbs = {
        .on_rx_done = twai_rx_cb,
    };
    ESP_ERROR_CHECK(twai_node_register_event_callbacks(node_hdl, &user_cbs, NULL));
    ESP_ERROR_CHECK(twai_node_enable(node_hdl));
    gpio_config_t gpio_cfg = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << 25,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type =  GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&gpio_cfg));
    gpio_num_t gpio_num = GPIO_NUM_25;
    uint32_t level = 1;
    ESP_ERROR_CHECK(gpio_set_level(gpio_num, level));
    while(true)
    {
        uint16_t incoming_readings;
        int16_t decoded_temp;
        if(xQueueReceive(RTOS_QUEUE, &incoming_readings, pdMS_TO_TICKS(3100)) == pdTRUE)
        {
            decoded_temp = incoming_readings;
            if(decoded_temp == INT16_MIN)
            {
                printf("Error Detected: Possible short or disconnect\n");
                level = 1;
                ESP_ERROR_CHECK(gpio_set_level(gpio_num, level));
            }
            else
            {
                double temp = decoded_temp/(double)100;
                if(temp >= 25)
                {
                    level = 1;
                }
                else if(temp <= 22)
                {
                    level = 0;
                }
                ESP_ERROR_CHECK(gpio_set_level(gpio_num, level));
                printf("Value: %.2fC\n", temp);
            }
        }
        else
        {
            printf("ERROR: CAN communication timeout\n");
            level = 1;
            ESP_ERROR_CHECK(gpio_set_level(gpio_num, level));
        }
        
    }
}


