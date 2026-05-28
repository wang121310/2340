/*******************************************************************************
 * @file ttc_util.c
 *
 * @brief 通用工具函数实现
 *
 *
 *
 * @version 1.0.0
 * @date 2026-05-16
 * @author
 * - Trae AI
 ******************************************************************************/


/*******************************************************************************
 * INCLUDES
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "os_sched.h"
#include "ttc_util.h"

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  十六进制字符串转字节数组
 * @param  p_text  十六进制字符串指针
 * @param  text_len 字符串长度
 * @param  p_out   输出字节数组指针
 * @param  out_max 输出数组最大容量
 * @return 转换后的字节长度，失败返回 -1
 ******************************************************************************/
int16_t ttc_util_hex_to_bytes(const uint8_t *p_text, uint16_t text_len,
                              uint8_t *p_out, uint16_t out_max)
{
    uint16_t i;
    uint16_t out_len = 0;

    if (p_text == NULL || p_out == NULL || (text_len & 0x01U) != 0U) {
        return -1;
    }

    for (i = 0; i < text_len; i += 2) {
        char tmp[3];
        char *endptr = NULL;
        long value;

        if (out_len >= out_max) {
            return -1;
        }

        tmp[0] = (char)p_text[i];
        tmp[1] = (char)p_text[i + 1];
        tmp[2] = '\0';
        value = strtol(tmp, &endptr, 16);
        if (endptr == NULL || *endptr != '\0' || value < 0 || value > 0xFF) {
            return -1;
        }

        p_out[out_len++] = (uint8_t)value;
    }

    return (int16_t)out_len;
}

/*******************************************************************************
 * @brief  字节数组转十六进制字符串
 * @param  p_data  字节数组指针
 * @param  data_len 字节长度
 * @param  p_out   输出字符串指针
 * @param  out_max 输出字符串最大容量
 * @return 转换后的字符串长度，失败返回 -1
 ******************************************************************************/
int16_t ttc_util_bytes_to_hex(const uint8_t *p_data, uint16_t data_len,
                              char *p_out, uint16_t out_max)
{
    uint16_t i;

    if (p_data == NULL || p_out == NULL || out_max < (uint16_t)(data_len * 2U + 1U)) {
        return -1;
    }

    for (i = 0; i < data_len; i++) {
        sprintf(&p_out[i * 2U], "%02X", p_data[i]);
    }

    return (int16_t)(data_len * 2U);
}

/*******************************************************************************
 * @brief  将文本解析为无符号整数
 * @param  p_text   文本数据指针
 * @param  text_len 文本长度
 * @param  base     进制, 常用 10/16
 * @param  p_value  输出数值
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_parse_text_u32(const uint8_t *p_text, uint16_t text_len, int base,
                             uint32_t *p_value)
{
    char tmp[24];
    char *endptr = NULL;
    unsigned long value;

    if (p_text == NULL || p_value == NULL || text_len == 0U || text_len >= sizeof(tmp)) {
        return false;
    }

    memcpy(tmp, p_text, text_len);
    tmp[text_len] = '\0';

    value = strtoul(tmp, &endptr, base);
    if (endptr == NULL || *endptr != '\0') {
        return false;
    }

    *p_value = (uint32_t)value;
    return true;
}

/*******************************************************************************
 * @brief  将格式化文本写入输出缓冲区
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @param  fmt       printf 风格格式串
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_write_ascii(uint8_t *p_out, uint16_t *p_out_len, const char *fmt, ...)
{
    va_list ap;
    int max_len;
    int len;

    if (p_out == NULL || p_out_len == NULL || fmt == NULL || *p_out_len == 0U) {
        return false;
    }

    max_len = (int)*p_out_len;
    va_start(ap, fmt);
    len = vsnprintf((char *)p_out, (size_t)max_len, fmt, ap);
    va_end(ap);

    if (len < 0 || len >= max_len) {
        return false;
    }

    *p_out_len = (uint16_t)len;
    return true;
}

/*******************************************************************************
 * @brief  返回 8 位数据, 文本模式输出十进制字符串
 * @param  text_mode true=文本, false=原始字节
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_format_u8(bool text_mode, uint8_t value, uint8_t *p_out, uint16_t *p_out_len)
{
    if (text_mode) {
        return ttc_util_write_ascii(p_out, p_out_len, "%u", value);
    }

    if (p_out == NULL || p_out_len == NULL || *p_out_len < 1U) {
        return false;
    }

    p_out[0] = value;
    *p_out_len = 1U;
    return true;
}

/*******************************************************************************
 * @brief  返回 16 位数据, 文本模式输出十进制字符串
 * @param  text_mode true=文本, false=原始小端数据
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_format_u16(bool text_mode, uint16_t value, uint8_t *p_out, uint16_t *p_out_len)
{
    if (text_mode) {
        return ttc_util_write_ascii(p_out, p_out_len, "%u", value);
    }

    if (p_out == NULL || p_out_len == NULL || *p_out_len < sizeof(uint16_t)) {
        return false;
    }

    ttc_util_store_u16(p_out, value);
    *p_out_len = sizeof(uint16_t);
    return true;
}

/*******************************************************************************
 * @brief  返回 32 位数据, 文本模式输出十进制字符串
 * @param  text_mode true=文本, false=原始小端数据
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_format_u32(bool text_mode, uint32_t value, uint8_t *p_out, uint16_t *p_out_len)
{
    if (text_mode) {
        return ttc_util_write_ascii(p_out, p_out_len, "%lu", (unsigned long)value);
    }

    if (p_out == NULL || p_out_len == NULL || *p_out_len < sizeof(uint32_t)) {
        return false;
    }

    ttc_util_store_u32(p_out, value);
    *p_out_len = sizeof(uint32_t);
    return true;
}

/*******************************************************************************
 * @brief  返回 32 位十六进制数据, 文本模式输出 8 位 HEX
 * @param  text_mode true=文本, false=原始小端数据
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_format_hex_u32(bool text_mode, uint32_t value, uint8_t *p_out, uint16_t *p_out_len)
{
    if (text_mode) {
        return ttc_util_write_ascii(p_out, p_out_len, "%08lX", (unsigned long)value);
    }

    if (p_out == NULL || p_out_len == NULL || *p_out_len < sizeof(uint32_t)) {
        return false;
    }

    ttc_util_store_u32(p_out, value);
    *p_out_len = sizeof(uint32_t);
    return true;
}

/*******************************************************************************
 * @brief  复制一段原始字符串或字节数据
 * @param  p_value    输入数据
 * @param  value_len  数据长度
 * @param  p_out      输出缓冲区
 * @param  p_out_len  输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_copy_bytes(const uint8_t *p_value, uint16_t value_len,
                         uint8_t *p_out, uint16_t *p_out_len)
{
    if (p_out == NULL || p_out_len == NULL || *p_out_len < value_len) {
        return false;
    }

    if (value_len > 0U && p_value != NULL) {
        memcpy(p_out, p_value, value_len);
    }

    *p_out_len = value_len;
    return true;
}

/*******************************************************************************
 * @brief  返回一段字节数据, 文本模式输出 HEX 字符串
 * @param  text_mode true=文本, false=原始字节
 * @param  p_value   输入数据
 * @param  value_len 数据长度
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 ******************************************************************************/
bool ttc_util_format_hex_bytes(bool text_mode, const uint8_t *p_value, uint16_t value_len,
                               uint8_t *p_out, uint16_t *p_out_len)
{
    if (text_mode) {
        int16_t len;

        if (p_out == NULL || p_out_len == NULL) {
            return false;
        }

        len = ttc_util_bytes_to_hex(p_value, value_len, (char *)p_out, *p_out_len);
        if (len < 0) {
            return false;
        }

        *p_out_len = (uint16_t)len;
        return true;
    }

    return ttc_util_copy_bytes(p_value, value_len, p_out, p_out_len);
}

static ttcTxQueueElem_t *ttcTxQueue_allocElem(const uint8_t *pData, uint16_t size)
{
    ttcTxQueueElem_t *pElem;

    pElem = (ttcTxQueueElem_t *)malloc(sizeof(ttcTxQueueElem_t) + size);
    if (pElem == NULL) {
        return NULL;
    }

    pElem->pNext = NULL;
    pElem->len = size;
    pElem->pData = (uint8_t *)(pElem + 1);
    if (pData != NULL && size > 0U) {
        memcpy(pElem->pData, pData, size);
    }

    return pElem;
}

static void ttcTxQueue_pushTail(ttcTxQueue_t *handle, ttcTxQueueElem_t *pElem)
{
    pElem->pNext = NULL;
    if (handle->pTail == NULL) {
        handle->pHead = pElem;
    } else {
        handle->pTail->pNext = pElem;
    }

    handle->pTail = pElem;
    handle->queueNum++;
    handle->queueBytes += pElem->len;
}

static void ttcTxQueue_pushHead(ttcTxQueue_t *handle, ttcTxQueueElem_t *pElem)
{
    pElem->pNext = handle->pHead;
    handle->pHead = pElem;
    if (handle->pTail == NULL) {
        handle->pTail = pElem;
    }

    handle->queueNum++;
    handle->queueBytes += pElem->len;
}

static ttcTxQueueElem_t *ttcTxQueue_popHead(ttcTxQueue_t *handle)
{
    ttcTxQueueElem_t *pElem;

    pElem = handle->pHead;
    if (pElem == NULL) {
        return NULL;
    }

    handle->pHead = pElem->pNext;
    if (handle->pHead == NULL) {
        handle->pTail = NULL;
    }

    pElem->pNext = NULL;
    if (handle->queueNum > 0U) {
        handle->queueNum--;
    }
    if (handle->queueBytes >= pElem->len) {
        handle->queueBytes -= pElem->len;
    } else {
        handle->queueBytes = 0;
    }

    return pElem;
}

/*******************************************************************************
 * @brief  初始化发送队列
 * @param  handle 队列句柄
 * @return none
 ******************************************************************************/
void ttcTxQueue_init(ttcTxQueue_t *handle)
{
    if (handle == NULL) {
        return;
    }

    memset(handle, 0, sizeof(*handle));
    handle->flag.idleState = 1U;
}

/*******************************************************************************
 * @brief  往发送队列里面写数据
 * @param  handle 句柄
 * @param  pData  需要写入的数据
 * @param  size   需要写入数据的长度
 * @return 成功时返回 SUCCESS
 ******************************************************************************/
uint8_t ttcTxQueue_writeData(ttcTxQueue_t *handle, uint8_t *pData, uint16_t size)
{
    ttcTxQueueElem_t *pElem;

    if (handle == NULL || pData == NULL || size == 0U) {
        return FAILURE;
    }

    pElem = ttcTxQueue_allocElem(pData, size);
    if (pElem == NULL) {
        return INVALID_MEM_SIZE;
    }

    ttcTxQueue_pushTail(handle, pElem);
    ttcTxQueue_check(handle);
    return SUCCESS;
}

/*******************************************************************************
 * @brief  往发送队列写入一组带类型的数据
 * @param  handle 句柄
 * @param  type   数据类型
 * @param  pData  输入数据
 * @param  size   数据长度
 * @return 成功时返回 SUCCESS
 ******************************************************************************/
uint8_t ttcTxQueue_writeDataType(ttcTxQueue_t *handle, uint8_t type, uint8_t *pData,
                                 uint16_t size)
{
    ttcTxQueueElem_t *pElem;

    if (handle == NULL) {
        return FAILURE;
    }

    pElem = ttcTxQueue_allocElem(NULL, (uint16_t)(size + 1U));
    if (pElem == NULL) {
        return INVALID_MEM_SIZE;
    }

    pElem->pData[0] = type;
    if (pData != NULL && size > 0U) {
        memcpy(&pElem->pData[1], pData, size);
    }

    ttcTxQueue_pushTail(handle, pElem);
    ttcTxQueue_check(handle);
    return SUCCESS;
}

/*******************************************************************************
 * @brief  发送确认
 * @param  handle 队列句柄
 * @return none
 ******************************************************************************/
void ttcTxQueue_sendConfirm(ttcTxQueue_t *handle)
{
    if (handle == NULL || handle->pSendingData == NULL) {
        return;
    }

    free(handle->pSendingData);
    handle->pSendingData = NULL;
    handle->lastSendTick = os_sys_time_get();
    handle->flag.idleState = 1U;
    ttcTxQueue_check(handle);
}

/*******************************************************************************
 * @brief  发送取消
 * @param  handle 队列句柄
 * @return none
 ******************************************************************************/
void ttcTxQueue_sendCancel(ttcTxQueue_t *handle)
{
    if (handle == NULL || handle->pSendingData == NULL) {
        return;
    }

    if (handle->flag.failedResend) {
        ttcTxQueue_pushHead(handle, handle->pSendingData);
    } else {
        free(handle->pSendingData);
    }

    handle->pSendingData = NULL;
    handle->flag.idleState = 1U;
}

/*******************************************************************************
 * @brief  发送检查
 * @param  handle 队列句柄
 * @return none
 ******************************************************************************/
void ttcTxQueue_check(ttcTxQueue_t *handle)
{
    ttcTxQueueState_t state = TX_QUEUE_STA_ALLOW;
    uint64_t now_ms;
    uint8_t ret;

    if (handle == NULL) {
        return;
    }

    if (handle->pSendingData != NULL) {
        return;
    }

    if (handle->sendInterval > 0U) {
        now_ms = os_sys_time_get();
        if ((uint64_t)handle->sendInterval > (now_ms - handle->lastSendTick)) {
            return;
        }
    }

    if (handle->pHead == NULL) {
        if (!handle->flag.idleState && handle->allSendCompleteCb != NULL) {
            handle->allSendCompleteCb();
        }
        handle->flag.idleState = 1U;
        return;
    }

    if (handle->judgeSentConditionCb != NULL) {
        state = handle->judgeSentConditionCb();
    }

    if (state == TX_QUEUE_STA_PAUSE || state == TX_QUEUE_STA_REJECT) {
        handle->flag.idleState = 1U;
        return;
    }

    handle->pSendingData = ttcTxQueue_popHead(handle);
    if (handle->pSendingData == NULL) {
        handle->flag.idleState = 1U;
        return;
    }

    handle->flag.idleState = 0U;
    ret = (handle->writeToTargetCb != NULL) ?
          handle->writeToTargetCb(handle->pSendingData->pData, handle->pSendingData->len) :
          FAILURE;

    if (ret == SUCCESS) {
        handle->lastSendTick = os_sys_time_get();
        if (!handle->flag.sendConfirm) {
            free(handle->pSendingData);
            handle->pSendingData = NULL;
            /* Keep non-idle until the follow-up check observes an empty queue,
             * so allSendCompleteCb can fire for the last packet. */
            ttcTxQueue_check(handle);
        }
    } else {
        if (handle->flag.failedResend) {
            ttcTxQueue_pushHead(handle, handle->pSendingData);
        } else {
            free(handle->pSendingData);
        }
        handle->pSendingData = NULL;
        handle->flag.idleState = 1U;
    }
}

/*******************************************************************************
 * @brief  重置发送队列
 * @param  handle 队列句柄
 * @return none
 ******************************************************************************/
void ttcTxQueue_reset(ttcTxQueue_t *handle)
{
    ttcTxQueueElem_t *pElem;

    if (handle == NULL) {
        return;
    }

    if (handle->pSendingData != NULL) {
        free(handle->pSendingData);
        handle->pSendingData = NULL;
    }

    while ((pElem = ttcTxQueue_popHead(handle)) != NULL) {
        free(pElem);
    }

    handle->flag.idleState = 1U;
    handle->lastSendTick = 0;
}

/*******************************************************************************
 * @brief  队列查空
 * @param  handle 队列句柄
 * @return true=空, false=非空
 ******************************************************************************/
bool ttcTxQueue_empty(ttcTxQueue_t *handle)
{
    return (handle == NULL) ? true : (handle->pHead == NULL && handle->pSendingData == NULL);
}

/*******************************************************************************
 * @brief  删除队列头数据
 * @param  handle 队列句柄
 * @param  delLen 至少需要删除的字节长度
 * @return none
 ******************************************************************************/
void ttcTxQueue_deleteData(ttcTxQueue_t *handle, uint16_t delLen)
{
    uint32_t deleted = 0;
    ttcTxQueueElem_t *pElem;

    if (handle == NULL || delLen == 0U) {
        return;
    }

    while (deleted < delLen) {
        pElem = ttcTxQueue_popHead(handle);
        if (pElem == NULL) {
            break;
        }

        deleted += pElem->len;
        free(pElem);
    }
}

/*******************************************************************************
 * @brief  获取队列当前数据长度
 * @param  handle 队列句柄
 * @return 当前已缓存的字节数
 ******************************************************************************/
uint16_t ttcTxQueue_dataSize(const ttcTxQueue_t *handle)
{
    if (handle == NULL) {
        return 0;
    }

    if (handle->queueBytes > 0xFFFFU) {
        return 0xFFFFU;
    }

    return (uint16_t)handle->queueBytes;
}

/*******************************************************************************
 * @brief  从字节数组加载 16 位无符号整数 (小端)
 * @param  p_data 字节数组指针
 * @return 16 位无符号整数
 ******************************************************************************/
uint16_t ttc_util_load_u16(const uint8_t *p_data)
{
    uint16_t value = 0;
    memcpy(&value, p_data, sizeof(value));
    return value;
}

/*******************************************************************************
 * @brief  从字节数组加载 32 位无符号整数 (小端)
 * @param  p_data 字节数组指针
 * @return 32 位无符号整数
 ******************************************************************************/
uint32_t ttc_util_load_u32(const uint8_t *p_data)
{
    uint32_t value = 0;
    memcpy(&value, p_data, sizeof(value));
    return value;
}

/*******************************************************************************
 * @brief  将 16 位无符号整数存储到字节数组 (小端)
 * @param  p_out 输出字节数组指针
 * @param  value 要存储的 16 位整数
 * @return none
 ******************************************************************************/
void ttc_util_store_u16(uint8_t *p_out, uint16_t value)
{
    memcpy(p_out, &value, sizeof(value));
}

/*******************************************************************************
 * @brief  将 32 位无符号整数存储到字节数组 (小端)
 * @param  p_out 输出字节数组指针
 * @param  value 要存储的 32 位整数
 * @return none
 ******************************************************************************/
void ttc_util_store_u32(uint8_t *p_out, uint32_t value)
{
    memcpy(p_out, &value, sizeof(value));
}
