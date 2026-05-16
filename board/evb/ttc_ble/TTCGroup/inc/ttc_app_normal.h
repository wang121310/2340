/*******************************************************************************
 * @file      ttc_app_normal.h
 * @brief     TTC 正常模式 (透传) 初始化接口
 * @version   1.0.0
 * @date      2026-05-14
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_APP_NORMAL_H
#define TTC_APP_NORMAL_H

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * INCLUDES
 */
#include <stdint.h>
#include <gap_le.h>
#include <gap_msg.h>
#include <profile_server.h>

/*******************************************************************************
* GLOBAL VARIABLES
*/

/** @brief 透传 GATT 服务 ID */
extern T_SERVER_ID ttc_pt_srv_id;

/** @brief 当前 BLE 连接 ID (0=未连接) */
extern uint8_t ttc_pt_conn_id;

/*******************************************************************************
 * FUNCTIONS
 */

/**
 * @brief  正常模式 GAP 初始化 — 配置广播/连接参数
 *         调用 le_set_gap_param() / le_adv_set_param() 后注册 GAP 回调
 */
void ttc_app_normal_gap_init(void);

/**
 * @brief  正常模式 Profile 初始化 — 注册透传 GATT 服务
 *         调用 server_init() + ttc_profile_add_service() + server_register_app_cb()
 */
void ttc_app_normal_profile_init(void);

/**
 * @brief  正常模式任务初始化 — 创建 APP 主任务
 *         任务内部调用 gap_start_bt_stack() 启动协议栈, 然后进入事件循环
 */
void ttc_app_normal_task_init(void);

/**
 * @brief  正常模式 GAP 回调
 *         处理设备状态变更 / 连接建立断开 / MTU 更新
 */
T_APP_RESULT ttc_app_normal_gap_cb(uint8_t cb_type, void *p_cb_data);

/**
 * @brief  正常模式 Profile 回调
 *         处理 PROFILE_EVT_SEND_DATA_COMPLETE 确认
 */
T_APP_RESULT ttc_app_normal_profile_cb(T_SERVER_ID srv_id, void *p_data);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_APP_NORMAL_H */
