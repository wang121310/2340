/**
*****************************************************************************************
*     Copyright(c) 2020, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
   * @file      gpio_handle.h
   * @brief     Gathered sw timers and peripherals
   * @author    Astor
   * @date      2020-04-01
   * @version   v1.0
   **************************************************************************************
   * @attention
   * <h2><center>&copy; COPYRIGHT 2020 Realtek Semiconductor Corporation</center></h2>
   **************************************************************************************
  */

#include <stdint.h>
#include <stdbool.h>

extern bool allowedEnterDlps;

typedef enum
{
    MSG_BUTTON_SHORT_PRESS,
    MSG_BUTTON_LONG_PRESS
} T_BUTTON_PRESS_EVENT;

extern uint8_t keystatus;
void GPIO_LPN_Handler(void);
void gpio_config_init(void);
void sw_timer_init(void);
void start_led_flash(void);
void stop_led_flash(void);
void ChangeConnectionParameter(uint16_t min_interval, uint16_t max_interval, uint16_t latency,
                               uint16_t timeout);
void start_conn_update(void);

