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
#include "driver/ledc.h"
#include <math.h>

static const uint32_t FAN_MAX_DUTY = 1023;
static const float FAN_ON_TEMP = 25.0;
static const float FAN_OFF_TEMP = 22.0;
static const float FAN_FULL_TEMP = 30.0;
static const int CAN_TIMEOUT_MS = 3100;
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
static void set_fan_duty(uint32_t duty)
{
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0,duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE,LEDC_CHANNEL_0));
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
    .bit_timing.bitrate = 250000,  // 250 kbps bitrate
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
    ledc_timer_config_t timer_cfg = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 100,
        .timer_num = LEDC_TIMER_0,
        .clk_cfg = LEDC_AUTO_CLK, 
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));
    ledc_channel_config_t channel_cfg = {
        .gpio_num = 25,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = FAN_MAX_DUTY,
        .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel_cfg));
    while(true)
    {
        uint16_t incoming_readings;
        int16_t decoded_temp;
        if(xQueueReceive(RTOS_QUEUE, &incoming_readings, pdMS_TO_TICKS(CAN_TIMEOUT_MS)) == pdTRUE)
        {
            decoded_temp = incoming_readings;
            if(decoded_temp == INT16_MIN)
            {
                printf("Error Detected: Possible short or disconnect\n");
                set_fan_duty(FAN_MAX_DUTY);
            }
            else
            {
                double temp = decoded_temp/(double)100;
                if(temp >= FAN_FULL_TEMP)
                {
                    set_fan_duty(FAN_MAX_DUTY);
                }
                else if (temp >= FAN_ON_TEMP)
                {
                    set_fan_duty(roundf((1023*(((10*(double)temp)-200)/100))));
                }
                else if (temp <= FAN_OFF_TEMP)
                {
                    set_fan_duty(0);
                }
                printf("Value: %.2fC\n", temp);
            }
        }
        else
        {
            printf("ERROR: CAN communication timeout\n");
            set_fan_duty(FAN_MAX_DUTY);;
        }
        
    }
}


