/*******************************************************************************
 * @file      board.h
 * @brief     引脚定义 — 产测项目
 *
 *            引脚映射对应 CC2340 模组同等功能:
 *            - UART:  P3_0=TX, P3_1=RX
 *            - PTM检测: P2_0(LOW1), P2_1(LOW2), P2_2(HIG1), P2_3(HIG2)
 *            - 晶振输出: P1_3 (XTAL_OUT)
 *            - PWM输出:  P1_4 (PWM_1KHZ)
 *            - STATE:    P2_4 (连接状态)
 *            - BLE_CTRL: P2_5 (蓝牙控制)
 *            - WAKEUP:   P0_0 (唤醒)
 *            - INT:      P3_3 (中断)
 *
 * @version   1.0.0
 * @date      2026-05-15
 ******************************************************************************/

#ifndef _BOARD_H_
#define _BOARD_H_

#include "rtl876x.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DLPS_EN                              1
#define USE_USER_DEFINE_DLPS_EXIT_CB         1
#define USE_USER_DEFINE_DLPS_ENTER_CB        1

#define USE_I2C0_DLPS                        0
#define USE_I2C1_DLPS                        0
#define USE_TIM_DLPS                         0
#define USE_QDECODER_DLPS                    0
#define USE_IR_DLPS                          0
#define USE_RTC_DLPS                         0
#define USE_UART_DLPS                        0
#define USE_ADC_DLPS                         0
#define USE_SPI0_DLPS                        0
#define USE_SPI1_DLPS                        0
#define USE_SPI2W_DLPS                       0
#define USE_KEYSCAN_DLPS                     0
#define USE_DMIC_DLPS                        0
#define USE_GPIO_DLPS                        1
#define USE_PWM0_DLPS                        0
#define USE_PWM1_DLPS                        0
#define USE_PWM2_DLPS                        0
#define USE_PWM3_DLPS                        0

#define USE_IO_DRIVER_DLPS                   (USE_I2C0_DLPS | USE_I2C1_DLPS | USE_TIM_DLPS | USE_QDECODER_DLPS\
                                              | USE_IR_DLPS | USE_RTC_DLPS | USE_UART_DLPS | USE_SPI0_DLPS\
                                              | USE_SPI1_DLPS | USE_SPI2W_DLPS | USE_KEYSCAN_DLPS | USE_DMIC_DLPS\
                                              | USE_GPIO_DLPS | USE_USER_DEFINE_DLPS_EXIT_CB\
                                              | USE_RTC_DLPS | USE_PWM0_DLPS | USE_PWM1_DLPS | USE_PWM2_DLPS\
                                              | USE_PWM3_DLPS | USE_USER_DEFINE_DLPS_ENTER_CB)

/* UART 通信引脚 */
#define DATA_UART_TX_PIN                  P3_0
#define DATA_UART_RX_PIN                  P3_1

/* PTM 产测入口 GPIO 检测引脚 (与 CC2340 一致) */
#define PTM_PIN_LOW1                      P2_0    /* 需低电平 (接地) */
#define PTM_PIN_LOW2                      P2_1    /* 需低电平 (接地) */
#define PTM_PIN_HIG1                      P2_2    /* 需高电平 (接 VDD) */
#define PTM_PIN_HIG2                      P2_3    /* 需高电平 (接 VDD) */

/* 晶振输出引脚 (AT+FUNSTATE0=1: 32KHz输出) */
#define XTAL_OUT_PIN                      P1_3

/* PWM 输出引脚 (AT+FUNSTATE0=2: 1KHz PWM输出) */
#define PWM_1KHZ_PIN                      P1_4

/* 蓝牙状态/控制/唤醒/中断引脚 */
#define BLE_STATE_PIN                     P2_4    /* 连接状态输出 */
#define BLE_CTRL_PIN                      P2_5    /* 蓝牙控制输入 */
#define WAKEUP_PIN                        P0_0    /* 唤醒输入 */
#define INT_PIN                           P3_3    /* 中断输出 */

#ifdef __cplusplus
}
#endif

#endif /* _BOARD_H_ */
