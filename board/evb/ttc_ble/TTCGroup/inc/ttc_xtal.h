/*******************************************************************************
 * @file      ttc_xtal.h
 * @brief     TTC 晶振频偏测试模块
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_XTAL_H
#define TTC_XTAL_H

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * INCLUDES
 */
#include <stdint.h>

/*******************************************************************************
 * FUNCTIONS
 */

/**
 * @brief  晶振频偏测试
 *         调用 Auto_K_RF() (位于 auto_k_rf.a) 检测外部 40MHz 晶振频偏。
 *         芯片在 CH19 (2440 MHz) 进入接收模式，依赖外部 BLE 测试仪发出标准
 *         参考信号，测量实际频偏并与阈值比较。
 *
 *         硬件手册 (RTL8762C Hardware Instruction v3.0 4.1节):
 *         建议量产频偏测试标准定在 +/-35KHz ~ +/-40KHz (@ 2.44GHz)。
 *         Datasheet Table 5: 晶振 Frequency Tolerance +/-10ppm,
 *         Frequency Stability +/-10ppm, CL=7/9pF。
 *
 * @param  threshold_hz  频偏阈值 (单位: Hz, @ RF 频率 2.44GHz 处)
 *                        传 0 使用默认值 35000Hz (= 35KHz, 约 14.3ppm)
 * @param  result_val    输出: Auto_K_RF 返回的校准结果码
 * @return TTC_RESULT_PASS (频偏在阈值内) / TTC_RESULT_FAIL (频偏超限)
 */
uint8_t ttc_xtal_test(uint32_t threshold_hz, uint8_t *result_val);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_XTAL_H */
