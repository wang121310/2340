/*******************************************************************************
 * @file      ttc_uart.h
 * @brief     TTC UART 驱动 — TX/RX/波特率配置
 *
 * @version   1.0.0
 * @date      2026-05-15
 ******************************************************************************/

#ifndef TTC_UART_H
#define TTC_UART_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include "ttc_util.h"

#define TTC_UART_CFG_SIGN  0x55AA55AA

typedef struct {
    uint32_t sign;
    uint32_t baudrate;
    uint8_t  dataBits;
    uint8_t  stopBits;
    uint8_t  parity;
} ttcUartCfgFlash_t;

/*******************************************************************************
 * TYPEDEFS
 ******************************************************************************/

/**
 * @brief UART 控制块结构体 (与 CC2340 风格一致)
 */
typedef struct
{
    ttcTxQueue_t txQueue;           /* 发送队列 */
    uint8_t      uartEnabled;       /* UART 是否使能 (WAKEUP 有效) */
    uint8_t      dlpsAllowed;       /* 是否允许进入 DLPS */
    uint8_t      wakeupStateLast;   /* 上一次 WAKEUP 引脚电平 */
    uint8_t      wakeupCheckPending;/* 待处理的 WAKEUP 状态检查 */
    uint32_t     baudrate;          /* 当前波特率 */
    uint8_t      wordLen;           /* 数据位 (文档格式: 2=7bit, 3=8bit) */
    uint8_t      stopBits;          /* 停止位 (文档格式: 0=1bit, 1=2bit) */
    uint8_t      parity;            /* 校验 (文档格式: 0=none, 1=even, 2=odd) */
    uint64_t     intReleaseDeadline;/* INT 引脚释放截止时间 */
    uint64_t     wakeDelayDeadline; /* 唤醒后延迟发送截止时间 */
} ttcUart_t;

/*******************************************************************************
 * GLOBAL VARIABLES
 ******************************************************************************/
extern ttcUart_t ttcUart;

/*******************************************************************************
 * UART 接收回调: pData=接收数据, len=数据长度
 ******************************************************************************/
typedef void (*ttc_uart_rx_callback_t)(uint8_t *pData, uint16_t len);

/*******************************************************************************
 * FUNCTIONS
 ******************************************************************************/

void ttc_uart_init(uint32_t baudrate);
void ttc_uart_deinit(void);
bool ttc_uart_reconfig(uint32_t baudrate, uint8_t dataBits, uint8_t stopBits, uint8_t parity);
void ttc_uart_save_config(void);
bool ttc_uart_load_config(void);
void ttc_uart_send(uint8_t *pData, uint16_t len);
void ttc_uart_send_byte(uint8_t data);
void ttc_uart_set_rx_callback(ttc_uart_rx_callback_t cb);
void ttc_uart_process(void);
bool ttc_uart_is_sending(void);
void ttc_uart_fast_wakeup(void);
void ttc_uart_handle_wakeup_state(uint8_t wakeupState);
void ttc_uart_schedule_wakeup_check(void);
void ttc_uart_enter_dlps(void);
bool ttc_uart_can_sleep(void);
bool ttc_uart_dlps_allowed(void);
void ttc_uart_set_dlps_allowed(bool allowed);
uint8_t ttc_uart_get_wakeup_active_level(void);

#ifdef __cplusplus
}
#endif

#endif /* TTC_UART_H */
