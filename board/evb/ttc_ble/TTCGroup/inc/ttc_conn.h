/*******************************************************************************
 * @file      ttc_conn.h
 * @brief     TTC BLE 广播/连接测试模块
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_CONN_H
#define TTC_CONN_H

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
 * @brief  启动 BLE 可连接广播
 *         广播间隔 32ms~64ms，设备名 "TTC_BLE"
 * @param  none
 * @return TTC_RESULT_PASS 启动成功 / TTC_RESULT_FAIL 启动失败
 */
uint8_t ttc_conn_adv_start(void);

/**
 * @brief  停止 BLE 广播
 * @param  none
 * @return TTC_RESULT_PASS
 */
uint8_t ttc_conn_adv_stop(void);

/**
 * @brief  查询 BLE 连接状态
 * @param  connected  输出: 1=已被连接过, 0=从未连接
 * @return TTC_RESULT_PASS
 */
uint8_t ttc_conn_get_status(uint8_t *connected);

/**
 * @brief  设置连接状态 (由 GAP 回调 ttc_gap_callback 调用)
 * @param  status  1=已连接, 0=已断开
 * @return none
 */
void ttc_conn_set_established(uint8_t status);

/**
 * @brief  查询广播是否处于活动状态
 * @param  none
 * @return 1=广播活动中, 0=已停止
 */
uint8_t ttc_conn_is_adv_active(void);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_CONN_H */
