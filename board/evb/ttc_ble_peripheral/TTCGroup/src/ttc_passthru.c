/*******************************************************************************
 * @file ttc_passthru.c
 *
 * @brief UART <-> BLE 透传状态机实现
 *
 *
 *
 * @version 1.0.0
 * @date 2026-05-17
 * @author
 * - Trae AI
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include <string.h>
#include "ttc_ble.h"
#include "ttc_config.h"
#include "ttc_passthru.h"
#include "ttc_uart.h"
#include "ttc_util.h"

/*******************************************************************************
* LOCAL VARIABLES
*/
static struct
{
    ttcTxQueue_t txQueue;
    uint8_t      connId;
    uint16_t     mtu;
    uint8_t      notifyEnable;
} ttcPassthru;

/*******************************************************************************
 * LOCAL FUNCTIONS
 */
static uint16_t ttcPassthru_getPayloadMtu(void)
{
    return (ttcPassthru.mtu > 3U) ? (uint16_t)(ttcPassthru.mtu - 3U) : 20U;
}

static uint8_t txQueueCbWriteToTarget(uint8_t *pData, uint16_t len)
{
    if (ttcPassthru.connId == 0xFF || !ttcPassthru.notifyEnable || pData == NULL || len == 0U) {
        return FAILURE;
    }

    if (ttc_ble_send_notify(ttcPassthru.connId, 0, pData, (uint8_t)len) == 0) {
        return SUCCESS;
    }

    return FAILURE;
}

static ttcTxQueueState_t txQueueCbJudgeSentCondition(void)
{
    if (ttcPassthru.connId == 0xFF || !ttcPassthru.notifyEnable) {
        return TX_QUEUE_STA_PAUSE;
    }

    return TX_QUEUE_STA_ALLOW;
}

static void txQueueCbAllSendComplete(void)
{
}

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  透传模块初始化
 * @return none
 ******************************************************************************/
void ttcPassthru_init(void)
{
    memset(&ttcPassthru, 0, sizeof(ttcPassthru));
    ttcTxQueue_init(&ttcPassthru.txQueue);
    ttcPassthru.txQueue.flag.failedResend = 1U;
    ttcPassthru.txQueue.flag.sendConfirm = 0U;
    ttcPassthru.txQueue.judgeSentConditionCb = txQueueCbJudgeSentCondition;
    ttcPassthru.txQueue.writeToTargetCb = txQueueCbWriteToTarget;
    ttcPassthru.txQueue.allSendCompleteCb = txQueueCbAllSendComplete;
    ttcPassthru.connId = 0xFF;
    ttcPassthru.mtu = 23;
}

/*******************************************************************************
 * @brief  UART 数据写入透传队列
 * @param  pData 数据指针
 * @param  len    数据长度
 * @return none
 ******************************************************************************/
void ttcPassthru_writeData(uint8_t *pData, uint16_t len)
{
    uint16_t offset = 0;
    uint16_t chunkLen;
    uint16_t payloadMtu;
    uint8_t writeRet;

    if (pData == NULL || len == 0U) {
        return;
    }

    if (ttcPassthru.connId == 0xFF || !ttcPassthru.notifyEnable) {
        return;
    }

    if (ttcPassthru.txQueue.queueBytes >= PASSTHRU_TX_QUEUE_MAX_BYTES) {
        return;
    }

    payloadMtu = ttcPassthru_getPayloadMtu();
    while (offset < len) {
        chunkLen = (uint16_t)(len - offset);
        if (chunkLen > payloadMtu) {
            chunkLen = payloadMtu;
        }

        if ((ttcPassthru.txQueue.queueBytes + chunkLen) > PASSTHRU_TX_QUEUE_MAX_BYTES) {
            break;
        }

        writeRet = ttcTxQueue_writeData(&ttcPassthru.txQueue, &pData[offset], chunkLen);
        if (writeRet != SUCCESS) {
            break;
        }

        offset = (uint16_t)(offset + chunkLen);
    }
}

/*******************************************************************************
 * @brief  BLE 数据转发到 UART
 * @param  connId 连接 ID
 * @param  pData  数据指针
 * @param  len     长度
 * @return none
 ******************************************************************************/
void ttcPassthru_bleToUart(uint8_t connId, uint8_t *pData, uint16_t len)
{
    (void)connId;

    if (pData != NULL && len > 0U) {
        ttc_uart_send(pData, len);
    }
}

/*******************************************************************************
 * @brief  透传主处理循环 (UART -> BLE)
 * @return none
 ******************************************************************************/
void ttcPassthru_process(void)
{
    ttcTxQueue_check(&ttcPassthru.txQueue);
}

/*******************************************************************************
 * @brief  检查透传队列是否繁忙 (是否有待发送数据)
 * @return 1=繁忙, 0=空闲
 ******************************************************************************/
bool ttcPassthru_is_busy(void)
{
    return !ttcTxQueue_empty(&ttcPassthru.txQueue);
}

/*******************************************************************************
 * @brief  透传连接处理
 * @param  connId 连接 ID
 * @param  mtu     MTU 大小
 * @return none
 ******************************************************************************/
void ttcPassthru_onConnect(uint8_t connId, uint16_t mtu)
{
    ttcPassthru.connId = connId;
    ttcPassthru.mtu = mtu;
    ttcPassthru.notifyEnable = 0;
    ttcTxQueue_reset(&ttcPassthru.txQueue);
}

/*******************************************************************************
 * @brief  透传 MTU 更新处理
 * @param  connId 连接 ID
 * @param  mtu     MTU 大小
 * @return none
 ******************************************************************************/
void ttcPassthru_onMtuUpdate(uint8_t connId, uint16_t mtu)
{
    if (connId == ttcPassthru.connId) {
        ttcPassthru.mtu = mtu;
    }
}

/*******************************************************************************
 * @brief  透传断开处理
 * @return none
 ******************************************************************************/
void ttcPassthru_onDisconnect(void)
{
    ttcPassthru.connId = 0xFF;
    ttcPassthru.notifyEnable = 0;
    ttcTxQueue_reset(&ttcPassthru.txQueue);
}

/*******************************************************************************
 * @brief  设置 Notify 使能状态
 * @param  connId 连接 ID
 * @param  enable  1=开启, 0=关闭
 * @return none
 ******************************************************************************/
void ttcPassthru_setNotify(uint8_t connId, uint8_t enable)
{
    if (connId == ttcPassthru.connId) {
        ttcPassthru.notifyEnable = enable ? 1U : 0U;
        ttcTxQueue_check(&ttcPassthru.txQueue);
    }
}

/*******************************************************************************
 * @brief  Notify 发送完成回调
 * @return none
 ******************************************************************************/
void ttcPassthru_notifyDone(void)
{
    ttcTxQueue_check(&ttcPassthru.txQueue);
}
