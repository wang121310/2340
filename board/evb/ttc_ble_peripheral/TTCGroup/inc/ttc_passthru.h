/*******************************************************************************
 * @file ttc_passthru.h
 *
 * @brief UART <-> BLE 透传状态机接口
 *
 *
 *
 * @version 1.0.0
 * @date 2026-05-17
 * @author
 * - Trae AI
 ******************************************************************************/

#ifndef TTC_PASSTHRU_H
#define TTC_PASSTHRU_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*******************************************************************************
 * FUNCTIONS
 */

void ttcPassthru_init(void);
void ttcPassthru_process(void);
bool ttcPassthru_is_busy(void);
void ttcPassthru_writeData(uint8_t *pData, uint16_t len);
void ttcPassthru_bleToUart(uint8_t connId, uint8_t *pData, uint16_t len);
void ttcPassthru_onConnect(uint8_t connId, uint16_t mtu);
void ttcPassthru_onMtuUpdate(uint8_t connId, uint16_t mtu);
void ttcPassthru_onDisconnect(void);
void ttcPassthru_setNotify(uint8_t connId, uint8_t enable);
void ttcPassthru_notifyDone(void);

#ifdef __cplusplus
}
#endif

#endif /* TTC_PASSTHRU_H */
