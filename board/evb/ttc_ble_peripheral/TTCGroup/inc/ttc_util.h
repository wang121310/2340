/*******************************************************************************
 * @file ttc_util.h
 *
 * @brief TTC 通用工具函数声明
 *
 *
 *
 * @version 1.0.0
 * @date 2026-05-16
 * @author
 * - Trae AI
 ******************************************************************************/

#ifndef TTC_UTIL_H
#define TTC_UTIL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/*******************************************************************************
 * TYPEDEFS
 */
   #ifndef SUCCESS
#define SUCCESS                     0x00
#endif

#ifndef FAILURE
#define FAILURE                     0x01
#endif

#ifndef INVALID_MEM_SIZE
#define INVALID_MEM_SIZE            0x02
#endif

typedef enum
{
    TX_QUEUE_STA_ALLOW = 0,
    TX_QUEUE_STA_REJECT,
    TX_QUEUE_STA_PAUSE,
} ttcTxQueueState_t;

/*******************************************************************************
 * @brief  把队列数据写到目的地
 * @param  pData 需要写入的数据
 * @param  len   数据长度
 * @return SUCCESS=成功, FAILURE=失败
 ******************************************************************************/
typedef uint8_t (*txQueueCb_writeToTarget)(uint8_t *pData, uint16_t len);

/*******************************************************************************
 * @brief  判断发送条件
 * @return 参考 ttcTxQueueState_t
 ******************************************************************************/
typedef ttcTxQueueState_t (*txQueueCb_judgeSentCondition)(void);

/*******************************************************************************
 * @brief  队列全部发送完成回调
 * @return none
 ******************************************************************************/
typedef void (*txQueueCb_allSendComplete)(void);

typedef struct ttcTxQueueElem
{
    struct ttcTxQueueElem *pNext;
    uint16_t               len;
    uint8_t               *pData;
} ttcTxQueueElem_t;

typedef struct
{
    ttcTxQueueElem_t *pHead;
    ttcTxQueueElem_t *pTail;
    uint16_t          queueNum;
    uint32_t          queueBytes;
    ttcTxQueueElem_t *pSendingData;

    struct
    {
        uint8_t failedResend : 1;
        uint8_t sendConfirm  : 1;
        uint8_t idleState    : 1;
    } flag;

    uint32_t                        sendInterval;
    uint64_t                        lastSendTick;
    txQueueCb_judgeSentCondition    judgeSentConditionCb;
    txQueueCb_writeToTarget         writeToTargetCb;
    txQueueCb_allSendComplete       allSendCompleteCb;
} ttcTxQueue_t;

/*******************************************************************************
 * FUNCTIONS
 */

/**
 * @brief  HEX 文本转二进制
 * @param  p_text   HEX 文本
 * @param  text_len 文本长度
 * @param  p_out    输出缓冲区
 * @param  out_max  输出缓冲区大小
 * @return >=0 表示输出长度, <0 表示失败
 */
int16_t ttc_util_hex_to_bytes(const uint8_t *p_text, uint16_t text_len,
                              uint8_t *p_out, uint16_t out_max);

/**
 * @brief  二进制转 HEX 文本
 * @param  p_data   输入数据
 * @param  data_len 数据长度
 * @param  p_out    输出缓冲区
 * @param  out_max  输出缓冲区大小
 * @return >=0 表示输出长度, <0 表示失败
 */
int16_t ttc_util_bytes_to_hex(const uint8_t *p_data, uint16_t data_len,
                              char *p_out, uint16_t out_max);

/**
 * @brief  将文本解析为无符号整数
 * @param  p_text    文本数据
 * @param  text_len  文本长度
 * @param  base      进制, 常用 10/16
 * @param  p_value   输出数值
 * @return true=成功, false=失败
 */
bool ttc_util_parse_text_u32(const uint8_t *p_text, uint16_t text_len, int base,
                             uint32_t *p_value);

/**
 * @brief  将格式化文本写入输出缓冲区
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @param  fmt       printf 风格格式串
 * @return true=成功, false=失败
 */
bool ttc_util_write_ascii(uint8_t *p_out, uint16_t *p_out_len, const char *fmt, ...);

/**
 * @brief  返回 8 位数据, 文本模式输出十进制字符串
 * @param  text_mode true=文本, false=原始字节
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 */
bool ttc_util_format_u8(bool text_mode, uint8_t value, uint8_t *p_out, uint16_t *p_out_len);

/**
 * @brief  返回 16 位数据, 文本模式输出十进制字符串
 * @param  text_mode true=文本, false=原始小端数据
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 */
bool ttc_util_format_u16(bool text_mode, uint16_t value, uint8_t *p_out, uint16_t *p_out_len);

/**
 * @brief  返回 32 位数据, 文本模式输出十进制字符串
 * @param  text_mode true=文本, false=原始小端数据
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 */
bool ttc_util_format_u32(bool text_mode, uint32_t value, uint8_t *p_out, uint16_t *p_out_len);

/**
 * @brief  返回 32 位十六进制数据, 文本模式输出 8 位 HEX
 * @param  text_mode true=文本, false=原始小端数据
 * @param  value     输出值
 * @param  p_out     输出缓冲区
 * @param  p_out_len 输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 */
bool ttc_util_format_hex_u32(bool text_mode, uint32_t value, uint8_t *p_out, uint16_t *p_out_len);

/**
 * @brief  复制一段原始字符串或字节数据
 * @param  p_value    输入数据
 * @param  value_len  数据长度
 * @param  p_out      输出缓冲区
 * @param  p_out_len  输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 */
bool ttc_util_copy_bytes(const uint8_t *p_value, uint16_t value_len,
                         uint8_t *p_out, uint16_t *p_out_len);

/**
 * @brief  返回一段字节数据, 文本模式输出 HEX 字符串
 * @param  text_mode  true=文本, false=原始字节
 * @param  p_value    输入数据
 * @param  value_len  数据长度
 * @param  p_out      输出缓冲区
 * @param  p_out_len  输入为缓冲区大小, 输出为实际长度
 * @return true=成功, false=失败
 */
bool ttc_util_format_hex_bytes(bool text_mode, const uint8_t *p_value, uint16_t value_len,
                               uint8_t *p_out, uint16_t *p_out_len);

/**
 * @brief  初始化发送队列
 * @param  handle 队列句柄
 * @return none
 */
void ttcTxQueue_init(ttcTxQueue_t *handle);

/**
 * @brief  往发送队列写入一组数据
 * @param  handle 队列句柄
 * @param  pData  输入数据
 * @param  size   数据长度
 * @return SUCCESS=成功, INVALID_MEM_SIZE=内存不足, FAILURE=参数非法
 */
uint8_t ttcTxQueue_writeData(ttcTxQueue_t *handle, uint8_t *pData, uint16_t size);

/**
 * @brief  往发送队列写入一组带类型的数据
 * @param  handle 队列句柄
 * @param  type   数据类型
 * @param  pData  输入数据
 * @param  size   数据长度
 * @return SUCCESS=成功, INVALID_MEM_SIZE=内存不足, FAILURE=参数非法
 */
uint8_t ttcTxQueue_writeDataType(ttcTxQueue_t *handle, uint8_t type, uint8_t *pData,
                                 uint16_t size);

/**
 * @brief  发送确认
 * @param  handle 队列句柄
 * @return none
 */
void ttcTxQueue_sendConfirm(ttcTxQueue_t *handle);

/**
 * @brief  发送取消
 * @param  handle 队列句柄
 * @return none
 */
void ttcTxQueue_sendCancel(ttcTxQueue_t *handle);

/**
 * @brief  检查并推动队列发送
 * @param  handle 队列句柄
 * @return none
 */
void ttcTxQueue_check(ttcTxQueue_t *handle);

/**
 * @brief  重置发送队列并释放数据
 * @param  handle 队列句柄
 * @return none
 */
void ttcTxQueue_reset(ttcTxQueue_t *handle);

/**
 * @brief  队列是否为空
 * @param  handle 队列句柄
 * @return true=空, false=非空
 */
bool ttcTxQueue_empty(ttcTxQueue_t *handle);

/**
 * @brief  删除队列头部数据
 * @param  handle 队列句柄
 * @param  delLen 至少删除的总字节数
 * @return none
 */
void ttcTxQueue_deleteData(ttcTxQueue_t *handle, uint16_t delLen);

/**
 * @brief  获取队列当前缓存的总字节数
 * @param  handle 队列句柄
 * @return 当前缓存字节数
 */
uint16_t ttcTxQueue_dataSize(const ttcTxQueue_t *handle);

/**
 * @brief  读取 uint16 小端值
 * @param  p_data 输入数据
 * @return uint16 数值
 */
uint16_t ttc_util_load_u16(const uint8_t *p_data);

/**
 * @brief  读取 uint32 小端值
 * @param  p_data 输入数据
 * @return uint32 数值
 */
uint32_t ttc_util_load_u32(const uint8_t *p_data);

/**
 * @brief  写入 uint16 小端值
 * @param  p_out 输出缓冲区
 * @param  value 需要写入的数值
 * @return none
 */
void ttc_util_store_u16(uint8_t *p_out, uint16_t value);

/**
 * @brief  写入 uint32 小端值
 * @param  p_out 输出缓冲区
 * @param  value 需要写入的数值
 * @return none
 */
void ttc_util_store_u32(uint8_t *p_out, uint32_t value);

#ifdef __cplusplus
}
#endif

#endif /* TTC_UTIL_H */
