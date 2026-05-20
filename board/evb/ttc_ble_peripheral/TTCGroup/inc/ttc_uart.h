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

/*******************************************************************************
 * UART 接收回调: pData=接收数据, len=数据长度
 ******************************************************************************/
typedef void (*ttc_uart_rx_callback_t)(uint8_t *pData, uint16_t len);

/*******************************************************************************
 * FUNCTIONS
 ******************************************************************************/

void ttc_uart_init(uint32_t baudrate);
void ttc_uart_deinit(void);
void ttc_uart_send(uint8_t *pData, uint16_t len);
void ttc_uart_send_byte(uint8_t data);
void ttc_uart_set_rx_callback(ttc_uart_rx_callback_t cb);
void ttc_uart_process(void);
bool ttc_uart_is_sending(void);
void ttc_uart_fast_wakeup(void);
void ttc_uart_enter_dlps(void);
bool ttc_uart_can_sleep(void);
bool ttc_uart_dlps_allowed(void);
void ttc_uart_set_dlps_allowed(bool allowed);

#ifdef __cplusplus
}
#endif

#endif /* TTC_UART_H */
