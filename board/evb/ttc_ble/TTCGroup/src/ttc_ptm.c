/*******************************************************************************
 * @file      ttc_ptm.c
 * @brief     TTC DTM 射频测试模块
 *
 * @details   基于 gap_dtm.h API 封装 BLE Direct Test Mode 射频测试:
 *           - RX 测试: 芯片进入接收模式，由外部测试仪发送 PRBS9 数据包
 *           - TX 测试: 芯片在指定信道发送 37字节 PRBS9 数据包
 *           - 停止测试: 调用 le_dtm_test_end() 后轮询等待 GAP 回调返回包数
 *
 *           外部依赖: BLE 测试仪 (如 8852B / CMW270 / CMW500)
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include "gap_dtm.h"
#include "ttc_config.h"
#include "ttc_cmd.h"
#include "ttc_ptm.h"
#include "trace.h"

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief DTM 测试实际收发包数 (由 GAP 回调填充) */
static uint16_t         ptm_packet_count  = 0;

/** @brief DTM 测试完成标志 (由 GAP 回调设置, ttc_ptm_end_test 轮询等待) */
static volatile uint8_t ptm_test_complete = 0;

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  DTM 接收测试 — 芯片进入指定信道 RX 模式
 *
 *         BT5 模式下调用 le_dtm_enhanced_receiver_test(), BT4.x 模式降级调用
 *         le_dtm_receiver_test()。信道号范围 0~39。
 *
 *         注意: 此函数仅启动测试, 实际收包数在停止测试时通过 GAP 回调异步返回。
 *
 * @param  channel  BLE 信道号 (0~39)，如 19 = 2440 MHz
 * @return TTC_RESULT_PASS 启动成功 / TTC_RESULT_FAIL 信道无效或 API 失败
 ******************************************************************************/
uint8_t ttc_ptm_rx_test(uint8_t channel)
{
    if (channel > 39) {
        return TTC_RESULT_FAIL;
    }

    T_GAP_CAUSE cause;
#if F_BT_LE_5_0_SUPPORT
    cause = le_dtm_enhanced_receiver_test(channel, 1, 0);
#else
    cause = le_dtm_receiver_test(channel);
#endif

    if (cause != GAP_CAUSE_SUCCESS) {
        APP_PRINT_ERROR0("ttc_ptm_rx_test: fail");
        return TTC_RESULT_FAIL;
    }

    return TTC_RESULT_PASS;
}

/*******************************************************************************
 * @brief  DTM 发送测试 — 芯片在指定信道发送 37字节 PRBS9 数据包
 *
 *         使用标准 BLE DTM 参数: 37 字节有效载荷, PRBS9 伪随机序列。
 *         依赖外部测试仪在对应信道测量 RF 功率和频偏。
 *
 * @param  channel  BLE 信道号 (0~39)
 * @return TTC_RESULT_PASS 启动成功 / TTC_RESULT_FAIL 信道无效或 API 失败
 ******************************************************************************/
uint8_t ttc_ptm_tx_test(uint8_t channel)
{
    if (channel > 39) {
        return TTC_RESULT_FAIL;
    }

    T_GAP_CAUSE cause;
#if F_BT_LE_5_0_SUPPORT
    cause = le_dtm_enhanced_transmitter_test(channel, 37, 0, 1);
#else
    cause = le_dtm_transmitter_test(channel, 37, 0);
#endif

    if (cause != GAP_CAUSE_SUCCESS) {
        APP_PRINT_ERROR0("ttc_ptm_tx_test: fail");
        return TTC_RESULT_FAIL;
    }

    return TTC_RESULT_PASS;
}

/*******************************************************************************
 * @brief  GAP 回调通知 DTM 测试已结束
 *         由 ttc_gap_callback 在收到 GAP_MSG_LE_DTM_TEST_END 时调用。
 *         填充收发包数并设置完成标志，唤醒 ttc_ptm_end_test() 的轮询等待。
 * @param  packet_count  GAP 回调上报的实际收发包数
 * @param  result        测试结果 (保留，供后续扩展)
 * @return none
 ******************************************************************************/
void ttc_ptm_on_test_end(uint16_t packet_count, uint8_t result)
{
    ptm_packet_count  = packet_count;
    (void)result;
    ptm_test_complete = 1;
}

/*******************************************************************************
 * @brief  停止 DTM 测试并等待 GAP 回调返回实际收发包数
 *
 *         调用 le_dtm_test_end() 发送停止命令后，轮询等待 GAP 回调
 *         设置 ptm_test_complete 标志。超时约 500ms (500000 次空循环)。
 *
 * @param  none
 * @return 收发包数 (成功) / 0xFFFF (API 失败或超时)
 ******************************************************************************/
uint16_t ttc_ptm_end_test(void)
{
    uint32_t timeout;

    ptm_test_complete = 0;
    ptm_packet_count  = 0;

    if (le_dtm_test_end() != GAP_CAUSE_SUCCESS) {
        return 0xFFFF;
    }

    /* 轮询等待 GAP 回调，超时约 500ms */
    timeout = 500000;
    while (!ptm_test_complete && timeout > 0) {
        timeout--;
    }

    if (!ptm_test_complete) {
        APP_PRINT_ERROR0("ttc_ptm_end_test: timeout waiting for callback");
        return 0xFFFF;
    }

    return ptm_packet_count;
}
