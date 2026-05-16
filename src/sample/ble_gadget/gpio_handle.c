/**
*****************************************************************************************
*     Copyright(c) 2020, Realtek Semiconductor Corporation. All rights reserved.
*****************************************************************************************
   * @file      gpio_handle.c
   * @brief     Gathered sw timers and peripherals
   * @author    Astor
   * @date      2020-04-01
   * @version   v1.0
   **************************************************************************************
   * @attention
   * <h2><center>&copy; COPYRIGHT 2020 Realtek Semiconductor Corporation</center></h2>
   **************************************************************************************
  */

/*============================================================================*
 *                              Header Files
 *============================================================================*/
#include <board.h>
#include <rtl876x_pinmux.h>
#include <rtl876x_gpio.h>
#include <rtl876x_rcc.h>
#include <rtl876x_nvic.h>
#include <app_msg.h>
#include <app_task.h>
#include <gpio_handle.h>
#include <os_timer.h>
#include <trace.h>
#include <gap_conn_le.h>
/*============================================================================*
 *                              Variables
 *============================================================================*/
uint8_t keystatus = 0;
static void *xTimerLongPress;
static void *xTimerAdvCtl;
static void *xTimerFlash;
static void *xTimerConnUpdate;

static bool is_long_press = false;

/*============================================================================*
 *                              Functions
 *============================================================================*/
//button use demo
void gpio_driver_init(void)
{
    RCC_PeriphClockCmd(APBPeriph_GPIO, APBPeriph_GPIO_CLOCK, ENABLE);
}

void gpio_config_init(void)
{
    gpio_driver_init();
    Pad_Config(LPN_BUTTON, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE,
               PAD_OUT_LOW);
    Pad_Config(LED_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_LOW);
    Pinmux_Config(LPN_BUTTON, DWGPIO);
    Pinmux_Config(LED_PIN, DWGPIO);

    GPIO_InitTypeDef GPIO_struct_init;
    GPIO_StructInit(&GPIO_struct_init);

    GPIO_struct_init.GPIO_Pin = GPIO_LPN_BUTTON;
    GPIO_struct_init.GPIO_Mode = GPIO_Mode_IN;
    GPIO_struct_init.GPIO_DebounceTime = 20;
    GPIO_struct_init.GPIO_ITTrigger = GPIO_INT_Trigger_EDGE;
    GPIO_struct_init.GPIO_ITCmd = ENABLE;
    GPIO_struct_init.GPIO_ITDebounce = GPIO_INT_DEBOUNCE_ENABLE;
    GPIO_struct_init.GPIO_ITPolarity = GPIO_INT_POLARITY_ACTIVE_LOW;
    GPIO_Init(&GPIO_struct_init);
    keystatus = GPIO_ReadInputDataBit(GPIO_LPN_BUTTON);

    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel = GPIO_LPN_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStruct);

    GPIO_MaskINTConfig(GPIO_LPN_BUTTON, DISABLE);
    GPIO_INTConfig(GPIO_LPN_BUTTON, ENABLE);

    GPIO_StructInit(&GPIO_struct_init);
    GPIO_struct_init.GPIO_Pin = GPIO_LED_PIN;
    GPIO_struct_init.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_struct_init.GPIO_ITCmd = DISABLE;
    GPIO_Init(&GPIO_struct_init);

    GPIO_ResetBits(GPIO_LED_PIN);
}


void GPIO_LPN_Handler(void)
{
    GPIO_MaskINTConfig(GPIO_LPN_BUTTON, ENABLE);

    keystatus = GPIO_ReadInputDataBit(GPIO_LPN_BUTTON);
    T_IO_MSG button_msg;
    if (keystatus == 0)
    {
        is_long_press = false;
        GPIO->INTPOLARITY |= GPIO_LPN_BUTTON;
        os_timer_start(&xTimerLongPress);
    }
    else
    {
        GPIO->INTPOLARITY &= ~GPIO_LPN_BUTTON;
        if (!is_long_press)
        {
            os_timer_stop(&xTimerLongPress);
            button_msg.type = IO_MSG_TYPE_GPIO;
            button_msg.subtype = MSG_BUTTON_SHORT_PRESS;
            app_send_msg_to_apptask(&button_msg);
        }
        is_long_press = false;
    }

    GPIO_ClearINTPendingBit(GPIO_LPN_BUTTON);
    GPIO_MaskINTConfig(GPIO_LPN_BUTTON, DISABLE);
}


void pTimerLongPressCallback(void *pTimer)
{
    T_IO_MSG button_msg;
    is_long_press = true;
    button_msg.type = IO_MSG_TYPE_GPIO;
    button_msg.subtype = MSG_BUTTON_LONG_PRESS;
    app_send_msg_to_apptask(&button_msg);
}

void pTimerAdvCtlCallback(void *pTimer)
{
    T_IO_MSG adv_msg;
    adv_msg.type = IO_MSG_TYPE_TIMER;
    app_send_msg_to_apptask(&adv_msg);
}

bool invert_led = true;
void pTimerFlashCallback(void *pTimer)
{
    if (invert_led)
    {
        GPIO_SetBits(GPIO_LED_PIN);
        invert_led = false;
    }
    else
    {
        GPIO_ResetBits(GPIO_LED_PIN);
        invert_led = true;
    }
}

void pTimerConnUpdateCallback(void *pTimer)
{
    T_IO_MSG msg;
    msg.type = IO_MSG_TYPE_TIMER;
    app_send_msg_to_apptask(&msg);
}

//software demo
void sw_timer_init(void)
{
    uint8_t ret;
    ret = os_timer_create(&xTimerLongPress, "xTimerLongPress", 0, 2000, false,
                          pTimerLongPressCallback);
    if (!ret)
    {
        APP_PRINT_ERROR0("xTimerLongPress create fail.");
    }

    ret = os_timer_create(&xTimerFlash, "xTimerFlash", 0, 1000, true, pTimerFlashCallback);
    if (!ret)
    {
        APP_PRINT_ERROR0("xTimerFlash create fail.");
    }

    ret = os_timer_create(&xTimerConnUpdate, "xTimerConnUpdate", 0, 10000, false,
                          pTimerConnUpdateCallback);
    if (!ret)
    {
        APP_PRINT_ERROR0("xTConnUpdate create fail.");
    }
}

void start_led_flash(void)
{
    allowedEnterDlps = false;
    os_timer_start(&xTimerFlash);
}

void stop_led_flash(void)
{
    allowedEnterDlps = true;
    os_timer_stop(&xTimerFlash);
    GPIO_ResetBits(GPIO_LED_PIN);
}

void start_conn_update(void)
{
    os_timer_start(&xTimerConnUpdate);
}

/**
 * @brief change peripheral interval and latency function
 * @param interval - connection interval;
 * @param latency - peripheral connection latency;
 * @param timeout - supervision time out;
 * @return none
 */
void ChangeConnectionParameter(uint16_t min_interval, uint16_t max_interval, uint16_t latency,
                               uint16_t timeout)
{
    le_update_conn_param(0, min_interval, max_interval, latency, timeout / 10, min_interval * 2 - 2,
                         max_interval * 2 - 2);
}

