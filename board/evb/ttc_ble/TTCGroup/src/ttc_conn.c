/*******************************************************************************
 * @file      ttc_conn.c
 * @brief     TTC BLE 广播/连接测试模块
 *
 * @details   验证 BLE 广播和可连接性:
 *           1. ttc_conn_adv_start() — 启动可连接广播 (间隔 32ms~64ms, 设备名 "TTC_BLE")
 *           2. PC/手机扫描确认能发现该设备，尝试连接
 *           3. GAP 回调 (ttc_gap_callback) 自动跟踪连接状态
 *           4. ttc_conn_get_status() — PC 可查询是否被连接过
 *
 *           注意: 此测试仅验证广播和可连接性，不进行 GATT 数据交互。
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include "gap_le.h"
#include "gap_adv.h"
#include "ttc_config.h"
#include "ttc_cmd.h"
#include "ttc_conn.h"
#include "trace.h"

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief 广播是否处于活动状态 */
static uint8_t conn_adv_active   = 0;

/** @brief 是否曾被 BLE 中心设备连接过 */
static uint8_t conn_established  = 0;

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  启动 BLE 可连接广播
 *         广播类型: ADV_IND (可连接非定向广播)
 *         广播间隔: 32ms ~ 64ms (0x0020 ~ 0x0040, 单位 0.625ms)
 *         设备名称: "TTC_BLE"
 * @param  none
 * @return TTC_RESULT_PASS 启动成功 / TTC_RESULT_FAIL 启动失败
 ******************************************************************************/
uint8_t ttc_conn_adv_start(void)
{
    uint16_t adv_min = 0x0020;  /* 32ms */
    uint16_t adv_max = 0x0040;  /* 64ms */

    le_adv_set_param(GAP_PARAM_ADV_INTERVAL_MIN, sizeof(uint16_t), (void *)&adv_min);
    le_adv_set_param(GAP_PARAM_ADV_INTERVAL_MAX, sizeof(uint16_t), (void *)&adv_max);

    uint8_t device_name[] = "TTC_BLE";
    le_set_gap_param(GAP_PARAM_DEVICE_NAME, sizeof(device_name), device_name);

    T_GAP_CAUSE cause = le_adv_start();
    if (cause != GAP_CAUSE_SUCCESS) {
        APP_PRINT_ERROR1("ttc_conn_adv_start: fail, cause=%d", cause);
        return TTC_RESULT_FAIL;
    }

    conn_adv_active = 1;
    return TTC_RESULT_PASS;
}

/*******************************************************************************
 * @brief  停止 BLE 广播
 * @param  none
 * @return TTC_RESULT_PASS
 ******************************************************************************/
uint8_t ttc_conn_adv_stop(void)
{
    le_adv_stop();
    conn_adv_active = 0;
    return TTC_RESULT_PASS;
}

/*******************************************************************************
 * @brief  查询 BLE 连接状态
 *         注意: 返回的是"是否曾被连接过"，不是"当前是否处于连接状态"
 * @param  connected  输出: 1=曾被连接过, 0=从未连接
 * @return TTC_RESULT_PASS
 ******************************************************************************/
uint8_t ttc_conn_get_status(uint8_t *connected)
{
    if (connected) {
        *connected = conn_established;
    }
    return TTC_RESULT_PASS;
}

/*******************************************************************************
 * @brief  设置连接状态
 *         由 ttc_gap_callback 在连接建立/断开时调用
 * @param  status  1=已连接, 0=已断开
 * @return none
 ******************************************************************************/
void ttc_conn_set_established(uint8_t status)
{
    conn_established = status;
}

/*******************************************************************************
 * @brief  查询广播是否处于活动状态
 * @param  none
 * @return 1=广播活动中, 0=已停止
 ******************************************************************************/
uint8_t ttc_conn_is_adv_active(void)
{
    return conn_adv_active;
}
