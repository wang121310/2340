/*******************************************************************************
 * @file      ttc_app_task.c
 * @brief     TTC 应用任务 + GAP 回调处理
 *
 * @details   GAP 回调 (ttc_gap_callback) 处理以下事件:
 *            1. DTM 测试启动/结束 — 通知 ttc_ptm 模块
 *            2. BLE 连接建立/断开 — 通知 ttc_conn 模块
 *
 *            产测主任务 (ttc_mp_task):
 *            - 初始化 BLE 栈 + UART 命令协议
 *            - 循环等待 GAP 消息并分发
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include <os_task.h>
#include <os_msg.h>
#include <gap.h>
#include <gap_le.h>
#include <gap_msg.h>
#include <app_msg.h>
#include "ttc_config.h"
#include "ttc_cmd.h"
#include "gap_dtm.h"

#if CONFIG_PTM_ENABLE
#include "ttc_ptm.h"
#endif

#if CONFIG_CONN_ENABLE
#include "ttc_conn.h"
#endif

#include "trace.h"

/*******************************************************************************
 * MACROS
 */

/** @brief 任务优先级 (0=最高, 数值越大优先级越低) */
#define TTC_APP_TASK_PRIORITY             1

/** @brief 任务栈大小 (单位: 字, 256*4 = 1024 字节) */
#define TTC_APP_TASK_STACK_SIZE           256 * 4

/** @brief 消息队列容量 */
#define TTC_MAX_GAP_MESSAGE               0x20
#define TTC_MAX_IO_MESSAGE                0x20
#define TTC_MAX_EVENT_MESSAGE             (TTC_MAX_GAP_MESSAGE + TTC_MAX_IO_MESSAGE)

/*******************************************************************************
* GLOBAL VARIABLES
*/
void *ttc_app_task_handle;                  //!< 任务句柄
void *ttc_evt_queue_handle;                 //!< GAP 事件队列句柄
void *ttc_io_queue_handle;                  //!< IO 消息队列句柄

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  GAP 回调处理
 *
 *         从 BLE 协议栈接收各种 GAP 事件:
 *         - DTM 测试启动 (RX/TX): 仅记录日志，不发送 UART 响应
 *         - DTM 测试结束: 通知 ttc_ptm_on_test_end() 唤醒 ttc_ptm_end_test()
 *         - 连接更新/断开: 通知 ttc_conn_set_established() 更新连接状态
 *
 * @param  cb_type    GAP 消息类型 (GAP_MSG_LE_DTM_* / GAP_MSG_LE_CONN_*)
 * @param  p_cb_data  回调数据 (T_LE_CB_DATA 指针)
 * @return T_APP_RESULT (APP_RESULT_SUCCESS)
 ******************************************************************************/
T_APP_RESULT ttc_gap_callback(uint8_t cb_type, void *p_cb_data)
{
    T_APP_RESULT   result = APP_RESULT_SUCCESS;
    T_LE_CB_DATA  *p_data = (T_LE_CB_DATA *)p_cb_data;

    switch (cb_type) {

#if CONFIG_PTM_ENABLE
    /*
     * DTM 接收测试启动 — 仅记录日志。
     * 实际的测试结果在 GAP_MSG_LE_DTM_TEST_END 中异步返回。
     */
    case GAP_MSG_LE_DTM_RECEIVER_TEST:
#if F_BT_LE_5_0_SUPPORT
    case GAP_MSG_LE_DTM_ENHANCED_RECEIVER_TEST:
#endif
        if (p_data->le_cause.cause == 0) {
            APP_PRINT_INFO0("DTM RX test started OK");
        } else {
            APP_PRINT_ERROR0("DTM RX test start FAIL");
        }
        break;

    /*
     * DTM 发送测试启动 — 仅记录日志。
     */
    case GAP_MSG_LE_DTM_TRANSMITTER_TEST:
#if F_BT_LE_5_0_SUPPORT
    case GAP_MSG_LE_DTM_ENHANCED_TRANSMITTER_TEST:
#endif
        if (p_data->le_cause.cause == 0) {
            APP_PRINT_INFO0("DTM TX test started OK");
        } else {
            APP_PRINT_ERROR0("DTM TX test start FAIL");
        }
        break;

    /*
     * DTM 测试结束 — 从 p_data->p_le_dtm_test_end_rsp 中提取包数和结果,
     * 通过 ttc_ptm_on_test_end() 通知 ttc_ptm 模块, 唤醒 ttc_ptm_end_test()
     * 中的轮询等待。
     */
    case GAP_MSG_LE_DTM_TEST_END:
        {
            uint16_t status = p_data->p_le_dtm_test_end_rsp->cause;
            if (status == 0) {
                uint16_t pkts = p_data->p_le_dtm_test_end_rsp->num_pkts;
                APP_PRINT_INFO1("DTM test end, packets=%d", pkts);
                ttc_ptm_on_test_end(pkts, TTC_RESULT_PASS);
            } else {
                APP_PRINT_ERROR0("DTM test end FAIL");
                ttc_ptm_on_test_end(0xFFFF, TTC_RESULT_FAIL);
            }
        }
        break;
#endif /* CONFIG_PTM_ENABLE */

#if CONFIG_CONN_ENABLE
    /*
     * BLE 连接建立 — 通知 ttc_conn 模块更新状态。
     * PC 可通过 CMD_CONN_STATUS 查询是否被连接过。
     */
    case GAP_MSG_LE_CONN_UPDATE_IND:
        ttc_conn_set_established(1);
        APP_PRINT_INFO0("BLE connection established");
        break;

    /*
     * BLE 连接状态变更 — 处理断开连接事件。
     * GAP_CONN_STATE_DISCONNECTED 表示连接已断开。
     */
    case GAP_MSG_LE_CONN_STATE_CHANGE:
        {
            T_GAP_CONN_STATE_CHANGE *conn_state =
                (T_GAP_CONN_STATE_CHANGE *)p_data->p_gap_state_msg;
            if (conn_state->new_state == GAP_CONN_STATE_DISCONNECTED) {
                ttc_conn_set_established(0);
                APP_PRINT_INFO0("BLE disconnected");
            }
        }
        break;
#endif /* CONFIG_CONN_ENABLE */

    default:
        break;
    }

    return result;
}

static void ttc_mp_task(void *pvParameters);

/*******************************************************************************
 * @brief  应用任务初始化
 *         创建产测主任务 "ttc_mp_task"，注册到 RTOS 调度器。
 *         注意: 此函数调用时 BLE 栈尚未启动，任务内部调用 gap_start_bt_stack()
 * @param  none
 * @return none
 ******************************************************************************/
void application_task_init(void)
{
    os_task_create(&ttc_app_task_handle, "ttc_mp_task", ttc_mp_task, 0,
                   TTC_APP_TASK_STACK_SIZE, TTC_APP_TASK_PRIORITY);
}

/*******************************************************************************
 * @brief  产测主任务
 *         1. 创建消息队列 (IO + Event)
 *         2. 启动 BLE 协议栈
 *         3. 初始化 UART 命令接收 (ttc_cmd_init)
 *         4. 循环: 接收 GAP 事件 → gap_handle_msg() 分发到 ttc_gap_callback
 * @param  p_param  未使用
 * @return none (永不返回)
 ******************************************************************************/
static void ttc_mp_task(void *p_param)
{
    uint8_t event;

    os_msg_queue_create(&ttc_io_queue_handle, TTC_MAX_IO_MESSAGE, sizeof(T_IO_MSG));
    os_msg_queue_create(&ttc_evt_queue_handle, TTC_MAX_EVENT_MESSAGE, sizeof(uint8_t));

    gap_start_bt_stack(ttc_evt_queue_handle, ttc_io_queue_handle, TTC_MAX_GAP_MESSAGE);

    ttc_cmd_init();

    APP_PRINT_INFO0("TTC MP firmware ready");

    while (1) {
        if (os_msg_recv(ttc_evt_queue_handle, &event, 0xffffffff) == true) {
            if (event == EVENT_IO_TO_APP) {
                T_IO_MSG io_msg;
                if (os_msg_recv(ttc_io_queue_handle, &io_msg, 0) == true) {
                    /* IO 消息处理 (如有需要可在此扩展) */
                }
            } else {
                gap_handle_msg(event);
            }
        }
    }
}
