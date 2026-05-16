/*******************************************************************************
 * @file      ttc_app_task.h
 * @brief     TTC BLE 应用任务 + GAP 回调声明
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_APP_TASK_H
#define TTC_APP_TASK_H

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * INCLUDES
 */
#include <stdint.h>
#include <gap_le.h>
#include <gap_msg.h>

/*******************************************************************************
 * FUNCTIONS
 */

/**
 * @brief  应用任务初始化 — 创建 mp_task 并启动调度器
 *         在 main() 中 le_register_app_cb() 之后调用
 * @param  none
 * @return none
 */
void application_task_init(void);

/**
 * @brief  GAP 回调处理 — 处理 DTM 测试结果和 BLE 连接事件
 *         在 main() 中通过 le_register_app_cb() 注册
 * @param  cb_type    GAP 消息类型 (GAP_MSG_LE_DTM_* / GAP_MSG_LE_CONN_*)
 * @param  p_cb_data  回调数据 (T_LE_CB_DATA 指针)
 * @return T_APP_RESULT
 */
T_APP_RESULT ttc_gap_callback(uint8_t cb_type, void *p_cb_data);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_APP_TASK_H */
