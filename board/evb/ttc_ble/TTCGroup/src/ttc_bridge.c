/*******************************************************************************
 * @file      ttc_bridge.c
 * @brief     TTC UART ↔ BLE 数据桥接实现
 *
 * @details   双向数据搬运:
 *           1. BLE→UART (ttc_bridge_ble_to_uart):
 *              手机写入 RX Characteristic → GATT Write 回调调用此函数 →
 *              逐字节通过 UART_SendData() 发出
 *
 *           2. UART→BLE (ttc_bridge_uart_push + ttc_bridge_process):
 *              UART 中断将字节推入环形缓冲 →
 *              主循环 ttc_bridge_process() 检测缓冲有数据且 Notify 已使能 →
 *              按 MTU-3 分包通过 ttc_profile_send_notify() 发送
 *
 *           流控: notify_bsy 标志确保上一包 Notify 完成前不发送下一包。
 *                 PROFILE_EVT_SEND_DATA_COMPLETE 回调清除 busy 标志。
 *
 * @version   1.0.0
 * @date      2026-05-14
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include <stddef.h>
#include "rtl876x_uart.h"
#include "ttc_config.h"
#include "ttc_profile.h"
#include "ttc_bridge.h"
#include "trace.h"

/*******************************************************************************
* GLOBAL VARIABLES
*/
ttc_bridge_t ttc_bridge;

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief 用于 Notify 分包发送的临时缓冲区 (MTU-3, 最大 247 字节) */
static uint8_t ttc_bridge_pkt_buf[247];

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  初始化桥接模块
 ******************************************************************************/
void ttc_bridge_init(void)
{
    ttc_bridge.uart_rx_ring.head = 0;
    ttc_bridge.uart_rx_ring.tail = 0;
    ttc_bridge.conn_id     = 0;
    ttc_bridge.notify_en   = 0;
    ttc_bridge.notify_bsy  = 0;
    ttc_bridge.mtu         = 23;  /* BLE 默认 MTU */
}

/*******************************************************************************
 * @brief  BLE→UART: 手机数据通过 UART 发出
 ******************************************************************************/
void ttc_bridge_ble_to_uart(uint8_t conn_id, uint8_t *data, uint16_t len)
{
    (void)conn_id;

    if (data == NULL || len == 0) {
        return;
    }

    for (uint16_t i = 0; i < len; i++) {
        uint32_t timeout = 100000;
        while (UART_GetFlagState(UART, UART_FLAG_THR_EMPTY) != SET) {
            if (--timeout == 0) {
                return;
            }
        }
        UART_SendData(UART, &data[i], 1);
    }
}

/*******************************************************************************
 * @brief  UART→BLE: 字节推入环形缓冲
 ******************************************************************************/
void ttc_bridge_uart_push(uint8_t byte)
{
    ttc_ringbuf_t *rb = &ttc_bridge.uart_rx_ring;
    uint16_t next = (rb->head + 1) % CONFIG_PT_UART_RX_BUF_SIZE;

    if (next != rb->tail) {
        rb->buf[rb->head] = byte;
        rb->head = next;
    }
    /* 满则静默丢弃 */
}

/*******************************************************************************
 * @brief  连接建立 — 记录状态
 ******************************************************************************/
void ttc_bridge_on_connect(uint8_t conn_id, uint16_t mtu)
{
    ttc_bridge.conn_id    = conn_id;
    ttc_bridge.mtu        = mtu;
    ttc_bridge.notify_en  = 0;
    ttc_bridge.notify_bsy = 0;

    /* 清空环形缓冲 */
    ttc_bridge.uart_rx_ring.head = 0;
    ttc_bridge.uart_rx_ring.tail = 0;

    APP_PRINT_INFO2("ttc_bridge: connected, conn_id=%d, mtu=%d", conn_id, mtu);
}

/*******************************************************************************
 * @brief  连接断开 — 清除状态
 ******************************************************************************/
void ttc_bridge_on_disconnect(void)
{
    ttc_bridge.conn_id    = 0;
    ttc_bridge.notify_en  = 0;
    ttc_bridge.notify_bsy = 0;

    APP_PRINT_INFO0("ttc_bridge: disconnected");
}

/*******************************************************************************
 * @brief  设置 Notify 使能状态
 ******************************************************************************/
void ttc_bridge_set_notify(uint8_t conn_id, uint8_t en)
{
    if (conn_id == ttc_bridge.conn_id) {
        ttc_bridge.notify_en = en ? 1 : 0;
        APP_PRINT_INFO1("ttc_bridge: notify %s", en ? "ENABLED" : "DISABLED");
    }
}

/*******************************************************************************
 * @brief  Notify 发送完成确认
 ******************************************************************************/
void ttc_bridge_notify_done(void)
{
    ttc_bridge.notify_bsy = 0;
}

/*******************************************************************************
 * @brief  主循环处理 — 检查环形缓冲并发送 BLE Notify
 *
 *         发送条件: Notify 已使能 ∧ 未在发送中 ∧ 缓冲非空
 *         每次最多发送一包 (MTU-3 字节)，剩余数据下次 process() 继续发送
 ******************************************************************************/
void ttc_bridge_process(void)
{
    if (!ttc_bridge.notify_en || ttc_bridge.notify_bsy) {
        return;
    }

    /* 需要有效的连接和服务 */
    extern T_SERVER_ID ttc_pt_srv_id;
    if (ttc_bridge.conn_id == 0 || ttc_pt_srv_id == 0xFF) {
        return;
    }

    ttc_ringbuf_t *rb = &ttc_bridge.uart_rx_ring;

    /* 计算缓冲中可用字节数 */
    uint16_t avail;
    if (rb->head >= rb->tail) {
        avail = rb->head - rb->tail;
    } else {
        avail = CONFIG_PT_UART_RX_BUF_SIZE - rb->tail + rb->head;
    }

    if (avail == 0) {
        return;
    }

    /* 单包最大有效载荷 = MTU - 3 */
    uint16_t max_pkt = (ttc_bridge.mtu > 3) ? (ttc_bridge.mtu - 3) : 20;
    uint16_t send_len = (avail > max_pkt) ? max_pkt : avail;

    /* 从环形缓冲拷贝数据 */
    for (uint16_t i = 0; i < send_len; i++) {
        ttc_bridge_pkt_buf[i] = rb->buf[rb->tail];
        rb->tail = (rb->tail + 1) % CONFIG_PT_UART_RX_BUF_SIZE;
    }

    /* 发送 Notify */
    ttc_bridge.notify_bsy = 1;
    ttc_profile_send_notify(ttc_bridge.conn_id, ttc_pt_srv_id,
                            TTC_PT_IDX_TX_CHAR, ttc_bridge_pkt_buf, send_len);
}
