/*******************************************************************************
 * @file      ttc_xtal.c
 * @brief     TTC 晶振频偏测试模块
 *
 * @details   通过调用 Auto_K_RF() (位于 bin/auto_k_rf.a) 检测外部 40MHz 晶振
 *           频偏是否在允许范围内。芯片在 CH19 (2440 MHz) 进入接收模式，
 *           依赖外部 BLE 测试仪发出标准参考信号。
 *
 *           硬件参考:
 *           - RTL8762C Hardware Instruction v3.0 4.1 节:
 *             量产频偏测试标准 +/-35KHz ~ +/-40KHz @ 2.44GHz
 *           - Datasheet Table 5 40MHz XTAL Specification:
 *             Frequency Tolerance +/-10ppm, Stability +/-10ppm,
 *             CL=7/9pF, Drive Level >= 100uW
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include "auto_k_rf.h"
#include "ttc_config.h"
#include "ttc_cmd.h"
#include "ttc_xtal.h"
#include "trace.h"

/*******************************************************************************
 * MACROS
 */

/**
 * @brief 默认晶振频偏阈值
 *        35KHz @ 2.44GHz = 约 14.3ppm
 *        硬件手册建议量产测试标准 +/-35KHz~+/-40KHz
 */
#define TTC_DEFAULT_XTAL_THRESHOLD_HZ      35000

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  晶振频偏测试
 *
 *         Auto_K_RF() 函数:
 *         - rx_channel: 19 (2440 MHz, BLE 广播信道)
 *         - freq_drift_threshold: 频偏阈值 (Hz, @ RF 频率)
 *         - cal_xtal_result: 输出校准结果
 *         - 返回值: K_RF_SUCCESS(0)=通过, 其他=失败
 *
 *         注意: 此测试必须有 BLE 测试仪在 CH19 发出标准信号，否则 K_RF 会返回失败。
 *
 * @param  threshold_hz  频偏阈值 (Hz @ 2.44GHz), 0=使用默认 35000Hz
 * @param  result_val    输出: Auto_K_RF 返回的校准结果码
 * @return TTC_RESULT_PASS (频偏在阈值内) / TTC_RESULT_FAIL (超限或未检测到信号)
 ******************************************************************************/
uint8_t ttc_xtal_test(uint32_t threshold_hz, uint8_t *result_val)
{
    uint8_t cal_result = 0;

    if (threshold_hz == 0) {
        threshold_hz = TTC_DEFAULT_XTAL_THRESHOLD_HZ;
    }

    uint8_t ret = Auto_K_RF(19, threshold_hz, &cal_result);

    if (result_val) {
        *result_val = cal_result;
    }

    if (ret == K_RF_SUCCESS) {
        APP_PRINT_INFO1("ttc_xtal_test: PASS, result=%d", cal_result);
        return TTC_RESULT_PASS;
    } else {
        APP_PRINT_ERROR2("ttc_xtal_test: FAIL, ret=%d, result=%d", ret, cal_result);
        return TTC_RESULT_FAIL;
    }
}
