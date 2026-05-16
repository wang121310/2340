/**
*********************************************************************************************************
*               Copyright(c) 2019, Realtek Semiconductor Corporation. All rights reserved.
**********************************************************************************************************
* @file     main.c
* @brief    This file provides demo code of gdma send data to gpio.
            This project uses GDMA+TIM+GPIO to implement the PWM function,
            and can dynamically change the duty cycle function of the PWM output.
* @details
* @author   yuan
* @date     2019-02-22
* @version  v1.0
*********************************************************************************************************
*/

/* Includes ------------------------------------------------------------------*/
#include "rtl876x_gdma.h"
#include "rtl876x_gpio.h"
#include "rtl876x_nvic.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_rcc.h"
#include "rtl876x_tim.h"
#include "trace.h"
#include "string.h"

/* Defines ------------------------------------------------------------------*/

#define GPIO_OUTPUT_PIN_0               P2_2
#define GPIO_PIN_OUTPUT                 GPIO_GetPin(GPIO_OUTPUT_PIN_0)

#define SYS_CLK    40000000
#define Baud_Rate  9600

#define PWM_TIMER_NUM                   TIM2
#define PWM_OUT_PIN_PINMUX              timer_pwm2

#define PWM_HIGH_COUNT                  (SYS_CLK/(Baud_Rate*2)-1)
#define PWM_LOW_COUNT                   (SYS_CLK/Baud_Rate-SYS_CLK/(Baud_Rate*2)-1)

#define GDMA_CHANNEL_NUM                2
#define GDMA_Channel                    GDMA_Channel2
#define GDMA_Channel_IRQn               GDMA0_Channel2_IRQn
#define GDMA_Channel_Handler            GDMA0_Channel2_Handler

#define GDMA_TRANSFER_SIZE              3072

#define MAX_UART_TRANSFER_SIZE          256

uint8_t uart_array[MAX_UART_TRANSFER_SIZE];

uint32_t GPIO_Ctl_Array[GDMA_TRANSFER_SIZE] = {0};

volatile bool channel_ready = true;
/**
  * @brief  Initialization of pinmux settings and pad settings.
  * @param  No parameter.
  * @return void
  */
void board_gpio_init(void)
{
    Pad_Config(GPIO_OUTPUT_PIN_0, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_ENABLE,
               PAD_OUT_HIGH);

    Pinmux_Config(GPIO_OUTPUT_PIN_0, DWGPIO);
}

/**
  * @brief  Initialize gpio peripheral.
  * @param  No parameter.
  * @return void
  */
void driver_gpio_init(void)
{
    /* Initialize gpio peripheral */
    RCC_PeriphClockCmd(APBPeriph_GPIO, APBPeriph_GPIO_CLOCK, ENABLE);

    GPIO_InitTypeDef GPIO_InitStruct;
    GPIO_StructInit(&GPIO_InitStruct);

    GPIO_InitStruct.GPIO_Pin    = GPIO_PIN_OUTPUT;
    GPIO_InitStruct.GPIO_Mode   = GPIO_Mode_OUT;
    GPIO_InitStruct.GPIO_ITCmd  = DISABLE;
    GPIO_InitStruct.GPIO_ControlMode = GPIO_HARDWARE_MODE;
    GPIO_Init(&GPIO_InitStruct);

}
/**
  * @brief  Initialize tim peripheral.
  * @param  No parameter.
  * @return void
*/
void driver_pwm_init(void)
{
    /* Initialize tim peripheral */
    RCC_PeriphClockCmd(APBPeriph_TIMER, APBPeriph_TIMER_CLOCK, ENABLE);

    TIM_TimeBaseInitTypeDef TIM_InitStruct;
    TIM_StructInit(&TIM_InitStruct);

    TIM_InitStruct.TIM_PWM_En = PWM_ENABLE;
    TIM_InitStruct.TIM_PWM_High_Count   = PWM_HIGH_COUNT;
    TIM_InitStruct.TIM_PWM_Low_Count    = PWM_LOW_COUNT;
    TIM_InitStruct.TIM_Mode = TIM_Mode_UserDefine;
    TIM_TimeBaseInit(PWM_TIMER_NUM, &TIM_InitStruct);

}

/**
  * @brief  Initialize gdma peripheral.
  * @param  No parameter.
  * @return void
*/
void driver_gdma_init(void)
{
    /* Set gdma with GDMA_Handshake_TIM2, msize=1, transfer width = 32 */
    RCC_PeriphClockCmd(APBPeriph_GDMA, APBPeriph_GDMA_CLOCK, ENABLE);

    GDMA_InitTypeDef GDMA_InitStruct;
    GDMA_StructInit(&GDMA_InitStruct);

    GDMA_InitStruct.GDMA_ChannelNum          = GDMA_CHANNEL_NUM;
    GDMA_InitStruct.GDMA_DIR                 = GDMA_DIR_MemoryToPeripheral;
    GDMA_InitStruct.GDMA_BufferSize          = GDMA_TRANSFER_SIZE;//determine total transfer size
    GDMA_InitStruct.GDMA_SourceInc           = DMA_SourceInc_Inc;
    GDMA_InitStruct.GDMA_DestinationInc      = DMA_DestinationInc_Fix;
    GDMA_InitStruct.GDMA_SourceDataSize      = GDMA_DataSize_Word;
    GDMA_InitStruct.GDMA_DestinationDataSize = GDMA_DataSize_Word;
    GDMA_InitStruct.GDMA_SourceMsize         = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_DestinationMsize    = GDMA_Msize_1;
    GDMA_InitStruct.GDMA_SourceAddr          = (uint32_t)GPIO_Ctl_Array;
    GDMA_InitStruct.GDMA_DestinationAddr     = (uint32_t)(0x40011200);//vendor gpio reg address
    GDMA_InitStruct.GDMA_DestHandshake       = GDMA_Handshake_TIM2;

    GDMA_Init(GDMA_Channel, &GDMA_InitStruct);

    /* GDMA irq config */
    NVIC_InitTypeDef NVIC_InitStruct;
    NVIC_InitStruct.NVIC_IRQChannel         = GDMA_Channel_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd      = (FunctionalState)ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPriority = 3;
    NVIC_Init(&NVIC_InitStruct);

    GDMA_INTConfig(GDMA_CHANNEL_NUM, GDMA_INT_Transfer, ENABLE);

    //GDMA_Cmd(GDMA_CHANNEL_NUM, ENABLE);

    /* Set timer toggle */
    TIM_Cmd(PWM_TIMER_NUM, ENABLE);
}


/**
  * @brief  Demo code of operation about pwm + gpio + gdma.
  * @param  No parameter.
  * @return void
*/
void simulate_uart_send(uint8_t *sdata, uint16_t size)
{
    int i, j;
    while (channel_ready == false);

    for (i = 0; i < 10; i++)
    {
        GPIO_Ctl_Array[i] = 0xffffffff;
    }

    for (i = 0; i < size; i++)
    {
        for (j = 0; j < 10; j++)
        {
            if (j == 0)
            {
                GPIO_Ctl_Array[(i + 1) * 10] = 0;
            }
            else if (j == 9)
            {
                GPIO_Ctl_Array[(i + 1) * 10 + 9] = 0xffffffff;
            }
            else
            {
                if (sdata[i] & (0x1 << (j - 1)))
                {
                    GPIO_Ctl_Array[(i + 1) * 10 + j] = 0xffffffff;
                }
                else
                {
                    GPIO_Ctl_Array[(i + 1) * 10 + j] = 0;
                }
            }
        }
    }
    channel_ready = false;
    GDMA_SetBufferSize(GDMA_Channel, 10 * (size + 1));
    GDMA_SetSourceAddress(GDMA_Channel, (uint32_t)GPIO_Ctl_Array);
    GDMA_Cmd(GDMA_CHANNEL_NUM, ENABLE);

}
void gdma_pwm_gpio_demo(void)
{

    board_gpio_init();
    driver_gpio_init();
    driver_pwm_init();
    driver_gdma_init();
    for (int i = 0; i < 64; i++)
    {
        uart_array[i] = i;
    }
    simulate_uart_send(uart_array, 64);
    for (int i = 0; i < 64; i++)
    {
        uart_array[i] = i + 64;
    }
    simulate_uart_send(uart_array, 64);
}

/**
  * @brief  Entry of app code
  * @return int (To avoid compile warning)
  */
int main(void)
{
    __enable_irq();
    gdma_pwm_gpio_demo();
    while (1)
    {
        __NOP();
        __NOP();
        __NOP();
        __NOP();
        __NOP();
        __NOP();
        __NOP();
    }
}

/**
  * @brief  GDMA0 channel interrupt handler function.
  * @param  No parameter.
  * @return void
*/
void GDMA_Channel_Handler(void)
{
    DBG_DIRECT("GDMA_Channel_Handler");
    GDMA_ClearINTPendingBit(GDMA_CHANNEL_NUM, GDMA_INT_Transfer);
    channel_ready = true;
}

/******************* (C) COPYRIGHT 2019 Realtek Semiconductor Corporation *****END OF FILE****/
