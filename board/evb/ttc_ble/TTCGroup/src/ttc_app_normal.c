/*******************************************************************************
 * @file      ttc_app_normal.c
 * @brief     TTC 正常模式 (透传) 初始化 + APP 主任务 + GAP/Profile 回调
 *
 * @details   启动流程:
 *           1. ttc_app_normal_gap_init()     — 配置 GAP 参数 (设备名/广播/连接)
 *           2. ttc_app_normal_profile_init() — 注册透传 GATT 服务
 *           3. ttc_app_normal_task_init()    — 创建 APP 主任务
 *           4. os_sched_start()             — 启动 RTOS 调度
 *
 *           主任务 (ttc_pt_main_task):
 *           - 创建消息队列, 启动 BLE 协议栈
 *           - 初始化 UART (透传模式) 和桥接模块
 *           - 启动 BLE 广播
 *           - 循环: 接收 GAP 事件 + 处理 UART→BLE 环形缓冲
 *
 * @version   1.0.0
 * @date      2026-05-14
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
#include <gap_adv.h>
#include <gap_conn_le.h>
#include <gap_msg.h>
#include <app_msg.h>
#include "ttc_config.h"
#include "ttc_profile.h"
#include "ttc_bridge.h"
#include "ttc_app_normal.h"
#include "trace.h"

/*******************************************************************************
 * MACROS
 */
#define TTC_PT_TASK_PRIORITY        1
#define TTC_PT_TASK_STACK_SIZE      256 * 4
#define TTC_MAX_GAP_MESSAGE         0x20
#define TTC_MAX_IO_MESSAGE          0x20
#define TTC_MAX_EVENT_MESSAGE       (TTC_MAX_GAP_MESSAGE + TTC_MAX_IO_MESSAGE)

/*******************************************************************************
* GLOBAL VARIABLES
*/
T_SERVER_ID ttc_pt_srv_id = 0xFF;      /* 透传服务 ID (0xFF=未注册) */
uint8_t    ttc_pt_conn_id = 0;         /* 当前 BLE 连接 ID (0=未连接) */

/*******************************************************************************
* LOCAL VARIABLES
*/
static void *ttc_pt_task_handle;       /* 主任务句柄 */
static void *ttc_pt_evt_queue;         /* GAP 事件队列 */
static void *ttc_pt_io_queue;          /* IO 消息队列 */

/* 广播数据 */
static const uint8_t ttc_pt_adv_data[] =
{
    0x02, GAP_ADTYPE_FLAGS,
    GAP_ADTYPE_FLAGS_LIMITED | GAP_ADTYPE_FLAGS_BREDR_NOT_SUPPORTED,
    0x0E, GAP_ADTYPE_LOCAL_NAME_COMPLETE,
    'T','T','C','_','P','A','S','S','T','H','R','U'
};

/*******************************************************************************
 * FUNCTIONS
 */

/* 外部声明 — ttc_cmd.c 中的透传 UART 初始化函数 */
extern void ttc_uart_init_for_passthru(void);

static void ttc_pt_main_task(void *p_param);

/*******************************************************************************
 * @brief  正常模式 GAP 初始化
 ******************************************************************************/
void ttc_app_normal_gap_init(void)
{
    uint8_t  dev_name[GAP_DEVICE_NAME_LEN] = CONFIG_PT_DEVICE_NAME;
    uint16_t appearance = GAP_GATT_APPEARANCE_UNKNOWN;

    uint8_t  adv_type  = GAP_ADTYPE_ADV_IND;
    uint16_t adv_min   = CONFIG_PT_ADV_INTERVAL_MIN;
    uint16_t adv_max   = CONFIG_PT_ADV_INTERVAL_MAX;
    uint8_t  adv_ch    = GAP_ADVCHAN_ALL;
    uint8_t  adv_flt   = GAP_ADV_FILTER_ANY;

    le_set_gap_param(GAP_PARAM_DEVICE_NAME, GAP_DEVICE_NAME_LEN, dev_name);
    le_set_gap_param(GAP_PARAM_APPEARANCE, sizeof(appearance), &appearance);

    le_adv_set_param(GAP_PARAM_ADV_EVENT_TYPE, sizeof(adv_type), &adv_type);
    le_adv_set_param(GAP_PARAM_ADV_INTERVAL_MIN, sizeof(adv_min), &adv_min);
    le_adv_set_param(GAP_PARAM_ADV_INTERVAL_MAX, sizeof(adv_max), &adv_max);
    le_adv_set_param(GAP_PARAM_ADV_CHANNEL_MAP, sizeof(adv_ch), &adv_ch);
    le_adv_set_param(GAP_PARAM_ADV_FILTER_POLICY, sizeof(adv_flt), &adv_flt);
    le_adv_set_param(GAP_PARAM_ADV_DATA, sizeof(ttc_pt_adv_data),
                     (void *)ttc_pt_adv_data);

    le_register_app_cb(ttc_app_normal_gap_cb);

    APP_PRINT_INFO0("ttc_app_normal_gap_init: OK");
}

/*******************************************************************************
 * @brief  正常模式 Profile 初始化
 ******************************************************************************/
void ttc_app_normal_profile_init(void)
{
    server_init(1);
    ttc_pt_srv_id = ttc_profile_add_service();
    server_register_app_cb(ttc_app_normal_profile_cb);

    APP_PRINT_INFO0("ttc_app_normal_profile_init: OK");
}

/*******************************************************************************
 * @brief  正常模式任务初始化
 ******************************************************************************/
void ttc_app_normal_task_init(void)
{
    os_task_create(&ttc_pt_task_handle, "ttc_pt_task", ttc_pt_main_task, 0,
                   TTC_PT_TASK_STACK_SIZE, TTC_PT_TASK_PRIORITY);
}

/*******************************************************************************
 * @brief  正常模式 APP 主任务
 ******************************************************************************/
static void ttc_pt_main_task(void *p_param)
{
    uint8_t event;

    os_msg_queue_create(&ttc_pt_io_queue, TTC_MAX_IO_MESSAGE, sizeof(T_IO_MSG));
    os_msg_queue_create(&ttc_pt_evt_queue, TTC_MAX_EVENT_MESSAGE, sizeof(uint8_t));

    gap_start_bt_stack(ttc_pt_evt_queue, ttc_pt_io_queue, TTC_MAX_GAP_MESSAGE);

    ttc_bridge_init();
    ttc_uart_init_for_passthru();

    le_adv_start();

    APP_PRINT_INFO0("TTC Passthru ready");

    while (1) {
        if (os_msg_recv(ttc_pt_evt_queue, &event, 100) == true) {
            if (event == EVENT_IO_TO_APP) {
                T_IO_MSG io_msg;
                if (os_msg_recv(ttc_pt_io_queue, &io_msg, 0) == true) {
                    /* IO 消息处理 (可扩展) */
                }
            } else {
                gap_handle_msg(event);
            }
        }
        ttc_bridge_process();
    }
}

/*******************************************************************************
 * @brief  正常模式 GAP 回调
 *         RTL8762C SDK 中所有状���消息均通过 p_gap_state_msg 传递
 ******************************************************************************/
T_APP_RESULT ttc_app_normal_gap_cb(uint8_t cb_type, void *p_cb_data)
{
    T_LE_CB_DATA *p_data = (T_LE_CB_DATA *)p_cb_data;

    switch (cb_type) {

    case GAP_MSG_LE_DEV_STATE_CHANGE: {
        T_GAP_DEV_STATE_CHANGE *ds =
            (T_GAP_DEV_STATE_CHANGE *)p_data->p_gap_state_msg;
        if (ds->new_state.gap_init_state == GAP_INIT_STATE_STACK_READY
            && ds->new_state.gap_adv_state == GAP_ADV_STATE_IDLE) {
            le_adv_start();
        }
        break;
    }

    case GAP_MSG_LE_CONN_STATE_CHANGE: {
        T_GAP_CONN_STATE_CHANGE *cs =
            (T_GAP_CONN_STATE_CHANGE *)p_data->p_gap_state_msg;

        if (cs->new_state == GAP_CONN_STATE_CONNECTED) {
            ttc_pt_conn_id = cs->conn_id;
            uint16_t mtu = 23;
            le_get_conn_param(GAP_PARAM_CONN_MTU_SIZE, &mtu, cs->conn_id);
            ttc_bridge_on_connect(cs->conn_id, mtu);
        } else if (cs->new_state == GAP_CONN_STATE_DISCONNECTED) {
            ttc_bridge_on_disconnect();
            ttc_pt_conn_id = 0;
            le_adv_start();
        }
        break;
    }

    case GAP_MSG_LE_CONN_MTU_INFO: {
        T_GAP_CONN_MTU_INFO *mi =
            (T_GAP_CONN_MTU_INFO *)p_data->p_gap_state_msg;
        if (ttc_bridge.conn_id == ttc_pt_conn_id) {
            ttc_bridge.mtu = mi->mtu_size;
        }
        break;
    }

    default:
        break;
    }

    return APP_RESULT_SUCCESS;
}

/*******************************************************************************
 * @brief  正常模式 Profile 回调
 ******************************************************************************/
T_APP_RESULT ttc_app_normal_profile_cb(T_SERVER_ID srv_id, void *p_data)
{
    if (srv_id == SERVICE_PROFILE_GENERAL_ID) {
        T_SERVER_APP_CB_DATA *p_param = (T_SERVER_APP_CB_DATA *)p_data;

        if (p_param->eventId == PROFILE_EVT_SEND_DATA_COMPLETE) {
            if (p_param->event_data.send_data_result.cause == GAP_SUCCESS) {
                ttc_bridge_notify_done();
            }
        }
    }

    return APP_RESULT_SUCCESS;
}
