/*******************************************************************************
 * @file      ttc_ble.h
 * @brief     TTC BLE 操作模块 — RTL8762 实现
 *
 *            封装 RTL8762 BLE GAP/GATT API, 与 CC2340 ttc_ble.c 功能对应:
 *            - BLE 栈初始化 (le_gap_init / gap_lib_init)
 *            - 广播配置和启停
 *            - 连接管理和事件回调
 *            - 配对/绑定 (Just Works / Passkey Entry)
 *            - GATT 服务/特征注册
 *            - 透传数据通道 (BLE ↔ UART)
 *
 *            当前 Phase 1 只实现 PTM 所需的最小 BLE 功能。
 *            Phase 2+ 将添加完整透传功能。
 *
 * @version   1.0.0
 * @date      2026-05-15
 ******************************************************************************/

#ifndef TTC_BLE_H
#define TTC_BLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <gap_le.h>
#include <gap_msg.h>
#include <app_msg.h>
#include "ttc_config.h"

/*******************************************************************************
 * CONSTANTS
 ******************************************************************************/

/* BLE 设备名称最大长度 (与 CC2340 GAP_DEVICE_NAME_LEN 一致) */
#define TTC_BLE_DEVICE_NAME_LEN       21

/* 广播数据最大长度 */
#define TTC_BLE_MAX_ADV_DATA_LEN      31

/* 连接列表大小 */
#define TTC_BLE_MAX_CONNS             CONFIG_BLE_MAX_CONNS

/* 无效连接句柄 */
#define TTC_BLE_CONNHANDLE_INVALID    0xFFFF

/* TTC 自定义 IO 消息 subtype */
#define TTC_IO_MSG_SUBTYPE_SYNC_CONN_PARAM  1U
#define TTC_IO_MSG_SUBTYPE_UART_WAKEUP      2U
#define TTC_IO_MSG_SUBTYPE_UART_SLEEP       3U
#define TTC_IO_MSG_SUBTYPE_UART_RX_DATA     4U

/*******************************************************************************
 * TYPEDEFS
 ******************************************************************************/

/**
 * @brief BLE 角色类型 (与 CC2340 ttcBleRole_t 一致)
 */
typedef enum {
    TTC_BLE_ROLE_ALL = 0,
    TTC_BLE_ROLE_CENTER,
    TTC_BLE_ROLE_PERIPH,
    TTC_BLE_ROLE_MAX,
} ttc_ble_role_t;

/**
 * @brief BLE 连接信息 (与 CC2340 ttcBleConnList_t 一致)
 */
typedef struct {
    uint16_t connHandle;            /* 连接句柄 */
    uint8_t  mac[6];                /* MAC 地址 */
    int8_t   rssi;                  /* RSSI 值 */
    uint8_t  role;                  /* 角色 */
    uint16_t mtu;                   /* MTU 大小 */
    uint8_t  disReason;             /* 断开原因 */
    uint16_t connInterval;          /* 连接间隔 */
    uint8_t  notifyEnabled;         /* Notify 是否使能 */
} ttc_ble_conn_t;

/**
 * @brief BLE 参数配置 (与 CC2340 ttBleObject_t 对应)
 */
typedef struct {
    /* 广播参数 */
    uint8_t  advHandle;             /* 广播句柄 */
    uint8_t  advData[TTC_BLE_MAX_ADV_DATA_LEN];
    uint8_t  advDataLen;
    uint8_t  scanRespData[TTC_BLE_MAX_ADV_DATA_LEN];
    uint8_t  scanRespDataLen;
    uint16_t advInterval;           /* 广播间隔 (单位 0.625ms, 默认 160=100ms) */
    uint8_t  advEnable;             /* 广播开关: 0=关, 1=开 */

    /* 连接参数 */
    uint16_t conInterval;           /* 连接间隔 (单位 1.25ms, 默认 16=20ms) */
    uint16_t slaveLatency;          /* 从机延迟 */
    uint16_t conTimeout;            /* 连接超时 (单位 10ms) */
    uint8_t  paraTimeout;           /* 参数更新延迟 (单位 1000ms, 默认 2) */

    /* 射频参数 */
    uint8_t  txPower;               /* 发射功率索引 (0~15, 默认 12=+5dBm) */
    uint8_t  rxGain;                /* 接收增益 (固定 1) */

    /* 配对参数 */
    uint8_t  pairMode;              /* 配对模式: 0=被动,1=JustWorks,2=Passkey */
    uint32_t pairCode;              /* 配对密码 (默认 123456) */

    /* 数据通道 */
    uint8_t  bleDataTxChan;         /* 当前发送通道索引 */
    uint8_t  bleDataRxChan;         /* 当前接收通道索引 */

    /* 设备名称 */
    uint8_t  devName[TTC_BLE_DEVICE_NAME_LEN + 1];
    uint8_t  advMfrSpc[ADV_MFR_SPC_LEN];
    uint8_t  advMfrSpcLen;
    uint8_t  advFullData[TTC_BLE_MAX_ADV_DATA_LEN];
    uint8_t  advFullDataLen;

    /* 功能状态 */
    uint8_t  funState0;
    uint8_t  funState1;
    uint8_t  wakeupPinEnableState;   /* WAKEUP 引脚有效电平 */
    uint8_t  intPinEnableState;      /* INT 引脚有效电平 */
    uint8_t  intPinRelease10ms;      /* 首次唤醒且暂无数据时 INT 保持 10ms */
    uint8_t  wakeDelayTx10ms;        /* 唤醒后延时 10ms 再输出数据 */

    /* 连接列表 */
    ttc_ble_conn_t connList[TTC_BLE_MAX_CONNS];
    bool connStateSendFlag[TTC_BLE_MAX_CONNS];

    /* GATT 特征句柄 (CC2340 使用, RTL8762 可不同) */
    uint16_t tcHandleWrite;         /* 0x1001 透传写入 */
    uint16_t tcHandleNotify;        /* 0x1002 透传通知 */
    uint16_t cmdHandleWrite;        /* 0x1003 命令写入 */
    uint16_t cmdHandleRead;         /* 0x1004 命令读取 */
    uint16_t cmdHandleWR;           /* 0x1005 命令读写 */

} ttc_ble_obj_t;

/**
 * @brief GAP 事件回调类型 (由应用层注册, 在 BLE 事件发生时被调用)
 */
typedef T_APP_RESULT (*ttc_ble_gap_cb_t)(uint8_t cb_type, void *p_cb_data);

/*******************************************************************************
* EXTERNAL VARIABLES
*******************************************************************************/

extern ttc_ble_obj_t ttcBle;

/*******************************************************************************
 * FUNCTIONS
 ******************************************************************************/

/**
 * @brief  BLE 模块初始化 (分配内存/初始化参数/注册事件)
 */
void ttc_ble_init(void);

/**
 * @brief  正常模式 GAP 初始化 (设备名/广播参数/回调注册)
 */
void ttc_ble_gap_init(void);

/**
 * @brief  BLE 栈启动 (任务侧创建消息队列并启动协议栈)
 */
void ttc_ble_start(void);

/**
 * @brief  BLE 栈 PTM 模式启动 (仅 DTM, 无广播/无 GATT)
 */
void ttc_ble_start_ptm(void);

/**
 * @brief  广播初始化 (配置广播数据和参数)
 */
void ttc_ble_adv_init(void);

/**
 * @brief  广播启停
 */
void ttc_ble_adv_enable(uint8_t flag);

/**
 * @brief  GATT Profile 初始化 (注册服务/特征)
 */
void ttc_ble_profile_init(void);

/**
 * @brief  获取连接数量
 */
uint8_t ttc_ble_get_conn_num(ttc_ble_role_t role);

/**
 * @brief  获取指定索引的连接句柄
 */
uint16_t ttc_ble_get_conn_handle(uint8_t connIndex);

/**
 * @brief  根据连接句柄获取索引
 */
uint8_t ttc_ble_get_conn_index(uint16_t connHandle);

/**
 * @brief  断开指定连接
 */
void ttc_ble_disconnect(uint8_t connIndex);

/**
 * @brief  断开所有连接
 */
void ttc_ble_disconnect_all(void);

/**
 * @brief  获取设备 MAC 地址
 */
void ttc_ble_get_mac(uint8_t *mac);

/**
 * @brief  获取事件队列句柄
 */
void *ttc_ble_get_evt_queue(void);

/**
 * @brief  获取 IO 队列句柄
 */
void *ttc_ble_get_io_queue(void);

/**
 * @brief  处理 GAP IO 消息
 */
void ttc_ble_handle_io_msg(void *p_io_msg);

/**
 * @brief  投递 TTC 自定义 IO 消息，并唤醒应用任务
 */
bool ttc_ble_post_io_message(uint16_t type, uint16_t subtype, uint32_t param);

/**
 * @brief  设置发射功率
 */
void ttc_ble_set_tx_power(uint8_t idx);

/**
 * @brief  读取 RSSI
 */
int8_t ttc_ble_read_rssi(uint8_t connIndex);

/**
 * @brief  配置配对模式
 */
void ttc_ble_set_pair_mode(void);

/**
 * @brief  发送 Notify 通知
 */
int ttc_ble_send_notify(uint16_t connHandle, uint16_t charHandle, uint8_t *pData, uint8_t len);

/**
 * @brief  连接参数更新请求
 */
void ttc_ble_update_conn_param(uint16_t connHandle);

/**
 * @brief  将当前连接参数同步到所有已连接链路
 */
void ttc_ble_sync_conn_param(void);

/**
 * @brief  注册 GAP 事件回调
 */
void ttc_ble_register_gap_cb(ttc_ble_gap_cb_t cb);

uint8_t ttc_ble_get_fun_state0(void);
uint8_t ttc_ble_get_fun_state1(void);

/**
 * @brief  启动 100ms 周期定时器任务
 */
void ttc_ble_start_100ms_timer(void);

uint8_t ttc_ble_get_conn_state(uint8_t connIndex);
void ttc_ble_on_profile_read(uint8_t conn_id, uint16_t attr_idx, uint8_t **pp_value, uint16_t *p_len);
void ttc_ble_on_profile_write(uint8_t conn_id, uint16_t attr_idx, uint8_t *pData, uint16_t len);
void ttc_ble_on_profile_cccd(uint8_t conn_id, uint16_t attr_idx, uint16_t cccbits);

#define TTC_BLE_CFG_SIGN  0x55AA55AA

typedef struct {
    uint32_t sign;
    uint32_t crc;

    uint8_t  devName[TTC_BLE_DEVICE_NAME_LEN + 1];
    uint16_t advInterval;
    uint16_t conInterval;
    uint16_t slaveLatency;
    uint16_t conTimeout;
    uint8_t  paraTimeout;
    uint8_t  txPower;
    uint8_t  pairMode;
    uint32_t pairCode;
    uint8_t  advMfrSpc[31];
    uint8_t  advMfrSpcLen;
    uint8_t  advFullData[31];
    uint8_t  advFullDataLen;
} ttcBleCfgFlash_t;

void ttc_ble_save_config(void);
bool ttc_ble_load_config(void);
void ttc_ble_restore_factory_config(bool preserve_name);
void ttc_ble_erase_config(void);

#ifdef __cplusplus
}
#endif

#endif /* TTC_BLE_H */
