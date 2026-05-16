/*******************************************************************************
 * @file      ttc_ptm.h
 * @brief     TTC DTM 射频测试模块
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_PTM_H
#define TTC_PTM_H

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
 * @brief  DTM 接收测试 — 芯片进入指定信道 RX 模式
 *         依赖外部测试仪发送 PRBS9 标准数据包
 * @param  channel  BLE 信道号 (0~39)，如 19 = 2440 MHz
 * @return TTC_RESULT_PASS 启动成功 / TTC_RESULT_FAIL 启动失败
 */
uint8_t ttc_ptm_rx_test(uint8_t channel);

/**
 * @brief  DTM 发送测试 — 芯片在指定信道发送 37字节 PRBS9 数据包
 *         依赖外部测试仪在对应信道测量 RF 功率和频偏
 * @param  channel  BLE 信道号 (0~39)
 * @return TTC_RESULT_PASS 启动成功 / TTC_RESULT_FAIL 启动失败
 */
uint8_t ttc_ptm_tx_test(uint8_t channel);

/**
 * @brief  停止 DTM 测试并等待 GAP 回调返回实际收发包数
 *         内部通过 le_dtm_test_end() 停止测试后，
 *         轮询等待 GAP 回调 GAP_MSG_LE_DTM_TEST_END 返回包数
 * @param  none
 * @return 收发包数 (超时或失败返回 0xFFFF)
 */
uint16_t ttc_ptm_end_test(void);

/**
 * @brief  GAP 回调通知 DTM 测试已结束 (由 ttc_gap_callback 调用)
 *         填充 packet_count 并设置完成标志，唤醒 ttc_ptm_end_test()
 * @param  packet_count  GAP 回调上报的实际收发包数
 * @param  result        测试结果 (TTC_RESULT_PASS / TTC_RESULT_FAIL)
 * @return none
 */
void ttc_ptm_on_test_end(uint16_t packet_count, uint8_t result);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_PTM_H */
