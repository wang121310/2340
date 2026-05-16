/**
*********************************************************************************************************
*               Copyright(c) 2018, Realtek Semiconductor Corporation. All rights reserved.
*********************************************************************************************************
* @file     board.h
* @brief    Pin definitions and dlps config
* @details
* @author   Ken Mei
* @date     2018-01-19
* @version  v0.1
* *********************************************************************************************************
*/

#ifndef _BOARD_H_
#define _BOARD_H_

#ifdef __cplusplus
extern "C" {
#endif

/* Defines ------------------------------------------------------------------*/
/** ADC pin define.
  */
#define ADC_SAMPLE_PIN_0                    P2_2
#define ADC_SAMPLE_PIN_1                    P2_3
/** ADC GDMA channel define.
  */
#define ADC_GDMA_CHANNEL_NUM                2
#define ADC_GDMA_Channel                    GDMA_Channel2
#define ADC_GDMA_Channel_IRQn               GDMA0_Channel2_IRQn
#define ADC_GDMA_Channel_Handler            GDMA0_Channel2_Handler


#define DLPS_EN                 0
/* if use user define dlps enter/dlps exit callback function */
#define USE_USER_DEFINE_DLPS_EXIT_CB        1
#define USE_USER_DEFINE_DLPS_ENTER_CB       1

/* if use any peripherals below, #define it 1 */
#define USE_I2C0_DLPS           0
#define USE_I2C1_DLPS           0
#define USE_TIM_DLPS            0
#define USE_QDECODER_DLPS       0
#define USE_IR_DLPS             0
#define USE_RTC_DLPS            0
#define USE_UART_DLPS           0
#define USE_ADC_DLPS            0
#define USE_SPI0_DLPS           0
#define USE_SPI1_DLPS           0
#define USE_SPI2W_DLPS          0
#define USE_KEYSCAN_DLPS        0
#define USE_DMIC_DLPS           0
#define USE_GPIO_DLPS           0


/* Do not modify USE_IO_DRIVER_DLPS macro */
#define USE_IO_DRIVER_DLPS   (USE_I2C0_DLPS | USE_I2C1_DLPS | USE_TIM_DLPS | USE_QDECODER_DLPS\
                              | USE_IR_DLPS | USE_RTC_DLPS | USE_UART_DLPS | USE_SPI0_DLPS\
                              | USE_SPI1_DLPS | USE_SPI2W_DLPS | USE_KEYSCAN_DLPS | USE_DMIC_DLPS\
                              | USE_GPIO_DLPS | USE_USER_DEFINE_DLPS_EXIT_CB\
                              | USE_RTC_DLPS | USE_USER_DEFINE_DLPS_ENTER_CB)
#ifdef __cplusplus
}
#endif

#endif

