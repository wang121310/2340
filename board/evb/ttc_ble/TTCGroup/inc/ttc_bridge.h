/*******************************************************************************
 * @file      ttc_bridge.h
 * @brief     TTC UART ↔ BLE 数据桥接模块
 *
 * @details   负责透传数据的双向搬运:
 *           - BLE Write → UART TX:  GATT 回调调用 ttc_bridge_ble_to_uart()
 *           - UART RX  → BLE Notify: 中断推入环形缓冲, 主循环 ttc_bridge_process()
 *                                     检测到数据后通过 server_send_data() 发送
 *
 * @version   1.0.0
 * @date      2026-05-14
 * @author
 * - TTC
 ******************************************************************************/

#ifndef TTC_BRIDGE_H
#define TTC_BRIDGE_H

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * INCLUDES
 */
#include <stdint.h>

/*******************************************************************************
 * TYPEDEFS
 */

/** @brief 环形缓冲区 */
typedef struct {
    uint8_t  buf[CONFIG_PT_UART_RX_BUF_SIZE];
    uint16_t head;      /* 写指针 */
    uint16_t tail;      /* 读指针 */
} ttc_ringbuf_t;

/** @brief 桥接模块状态 */
typedef struct {
    ttc_ringbuf_t uart_rx_ring;     /* UART 收到 → 待 BLE Notify 发送 */
    uint8_t       conn_id;          /* 当前 BLE 连接 ID */
    uint8_t       notify_en  : 1;   /* 手机是否已使能 TX Notify */
    uint8_t       notify_bsy : 1;   /* Notify 发送中 (等待完成确认) */
    uint16_t      mtu;              /* 当前协商的 MTU */
} ttc_bridge_t;

/*******************************************************************************
* GLOBAL VARIABLES
*/
extern ttc_bridge_t ttc_bridge;

/*******************************************************************************
 * FUNCTIONS
 */

/**
 * @brief  初始化桥接模块 (清空状态和缓冲区)
 */
void ttc_bridge_init(void);

/**
 * @brief  BLE→UART 方向: 手机写入 RX Characteristic → 通过 UART 发出
 *        由 GATT Write 回调调用
 * @param conn_id  连接 ID
 * @param data     数据
 * @param len      长度
 */
void ttc_bridge_ble_to_uart(uint8_t conn_id, uint8_t *data, uint16_t len);

/**
 * @brief  UART→BLE 方向: UART 收到 1 字节 → 推入环形缓冲
 *        由 UART 中断服务调用
 * @param byte  收到的字节
 */
void ttc_bridge_uart_push(uint8_t byte);

/**
 * @brief  连接建立时调用 — 记录连接 ID、MTU，清空缓冲区
 * @param conn_id  连接 ID
 * @param mtu      协商的 MTU
 */
void ttc_bridge_on_connect(uint8_t conn_id, uint16_t mtu);

/**
 * @brief  连接断开时调用 — 清除连接状态
 */
void ttc_bridge_on_disconnect(void);

/**
 * @brief  设置 TX Notify 使能状态 (由 CCCD 回调调用)
 * @param conn_id  连接 ID
 * @param en       1=使能, 0=禁止
 */
void ttc_bridge_set_notify(uint8_t conn_id, uint8_t en);

/**
 * @brief  Notify 发送完成确认 (由 PROFILE_EVT_SEND_DATA_COMPLETE 调用)
 *        清除 busy 标志，允许 process() 发送下一包
 */
void ttc_bridge_notify_done(void);

/**
 * @brief  主循环处理 — 检查环形缓冲并发送 BLE Notify
 *        在 APP 主任务 while(1) 中周期性调用
 */
void ttc_bridge_process(void);

/*******************************************************************************
*******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* TTC_BRIDGE_H */
