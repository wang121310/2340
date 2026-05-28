/*******************************************************************************
 * @file      ttc_factory.h
 * @brief     TTC 厂测模块 — 晶振测试/输出
 *
 *            与 CC2340 ttc_factory.c 功能一致:
 *            AT+FUNSTATE0=0  关闭输出
 *            AT+FUNSTATE0=1  输出 32KHz 时钟
 *            AT+FUNSTATE0=2  输出 1KHz PWM
 *            输出引脚: XTAL_TEST_PIN (P2_6)
 *
 * @version   1.0.0
 * @date      2026-05-15
 ******************************************************************************/

#ifndef TTC_FACTORY_H
#define TTC_FACTORY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*******************************************************************************
 * FUNCTIONS
 ******************************************************************************/

/**
 * @brief  晶振测试/输出
 * @param  mode  0=关闭, 1=输出32KHz, 2=输出1KHz PWM
 * @return 0=成功, 非0=失败
 */
uint8_t ttc_oscillator_test(uint8_t mode);

/**
 * @brief  恢复出厂设置
 */
void ttc_factory_restore(void);

#ifdef __cplusplus
}
#endif

#endif /* TTC_FACTORY_H */
