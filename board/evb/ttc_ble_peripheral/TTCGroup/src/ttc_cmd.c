/*******************************************************************************
 * @file ttc_cmd.c
 *
 * @brief TTC 命令处理 - RTL8762 统一实现
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform_utils.h"
#include "rtl876x.h"
#include "rtl876x_wdg.h"
#include "ttc_ble.h"
#include "ttc_uart.h"
#include "ttc_cmd.h"
#include "ttc_factory.h"
#include "ttc_gpio.h"
#include "ttc_ptm.h"
#include "ttc_uart.h"
#include "ttc_util.h"

/*******************************************************************************
 * MACROS
 */
#define ARRAY_SIZE(a)                   (sizeof(a) / sizeof((a)[0]))
#define TTC_CMD_STATUS_FROM_UTIL(ok)    ((ok) ? CMD_RET_RESPOND_OK : CMD_RET_ERR_LEN_OVER)

/*******************************************************************************
 * GLOBAL VARIABLES
 */
ttcCmdObject_t ttcCmd;

const ttcCmd_t ttcCmdTable[] = {
    { CMD_ID_TEST,         "",               0,  EXECUTE,              DEC,   CMD_SAVE(false) },
    { CMD_ID_BLE_NAME,     "+NAME",          5,  READ | WRITE,         ASCLL, CMD_SAVE(true) },
    { CMD_ID_DCH,          "+DCH",           4,  READ | WRITE,         DEC,   CMD_SAVE(false) },
    { CMD_ID_CON_INTERVAL, "+CON_INTERVAL", 13,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_ADV_INTERVAL, "+ADV_INTERVAL", 13,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_ADV_STATE,    "+ADV",           4,  READ | WRITE,         DEC,   CMD_SAVE(false) },
    { CMD_ID_CON_STATE,    "+STATE",         6,  READ,                 DEC,   CMD_SAVE(false) },
    { CMD_ID_CON_NUM,      "+CNNT_NUM",      9,  READ,                 DEC,   CMD_SAVE(false) },
    { CMD_ID_CON_DIS,      "+DIS",           4,  WRITE,                DEC,   CMD_SAVE(false) },
    { CMD_ID_CON_DISA,     "+DISA",          5,  EXECUTE,              DEC,   CMD_SAVE(false) },
    { CMD_ID_DEVID,        "+DEVID",         6,  READ,                 HEX,   CMD_SAVE(false) },
    { CMD_ID_TX_POWER,     "+TX",            3,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_VERSION,      "+VERION",        7,  READ,                 HEX,   CMD_SAVE(false) },
    { CMD_ID_SOFT_RST,     "+SOFT_RST",      9,  WRITE | EXECUTE,      DEC,   CMD_SAVE(false) },
    { CMD_ID_PARA_TIMEOUT, "+PARA_TIMEOUT", 13,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_IO_OUT,       "+IO",            3,  READ | WRITE,         HEX,   CMD_SAVE(false) },
    { CMD_ID_IO_DIR,       "+DIR",           4,  READ | WRITE,         HEX,   CMD_SAVE(false) },
    { CMD_ID_FUNSTATE0,    "+FUNSTATE0",    10,  READ | WRITE,         DEC,   CMD_SAVE(false) },
    { CMD_ID_FUNSTATE1,    "+FUNSTATE1",    10,  READ | WRITE,         DEC,   CMD_SAVE(false) },
    { CMD_ID_SYS_INFO,     "+SYS_INFO",      9,  READ,                 ASCLL, CMD_SAVE(false) },
    { CMD_ID_SLAVE_LATENCY,"+SLAVE_LATENCY",14,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_CON_TIMEOUT,  "+CONN_TIMEOUT", 13,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_PAIR_MODE,    "+PAIR_MODE",    10,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_PAIR_CODE,    "+PSWD",          5,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_RESTORE,      "+RESTORE",       8,  EXECUTE,              DEC,   CMD_SAVE(false) },
    { CMD_ID_ADV_MFR_SPC,  "+ADV_MFR_SPC",  12,  READ | WRITE,         HEX,   CMD_SAVE(true) },
    { CMD_ID_ADV_DATA,     "+ADV_DATA",      9,  READ | WRITE,         HEX,   CMD_SAVE(true) },
    { CMD_ID_UART_CFG,     "+UART_CFG",      9,  READ | WRITE,         DEC,   CMD_SAVE(true) },
    { CMD_ID_USER_SAVE,    "+USER_SAVE",     10,  EXECUTE,              DEC,   CMD_SAVE(false) },
#if CONFIG_PTM_TEST_AT
    { CMD_ID_PTM_MODE,     "+PTMTEST",       8,  WRITE,                DEC,   CMD_SAVE(false) },
#endif
};

/*******************************************************************************
 * LOCAL VARIABLES
 */
static uint8_t ttc_cmd_tx_buffer[CMD_MAX_BUFF];
static uint8_t ttc_cmd_rsp_buffer[CMD_MAX_BUFF];
static uint8_t tx_power_idx = TX_POWER_DEFAULT;
static bool reset_pending = false;
static T_SW_RESET_REASON reset_reason = UART_CMD_RESET;

/*******************************************************************************
 * LOCAL FUNCTIONS
 */
/*******************************************************************************
 * @brief  执行完整系统复位
 * @param  reason 复位原因, 记录到 AON/WDG 复位原因寄存器
 * @return none
 ******************************************************************************/
static void ttc_cmd_system_reset(T_SW_RESET_REASON reason)
{
    platform_delay_ms(100);
    WDG_SystemReset(RESET_ALL, reason);

    while (1) {
    }
}

/*******************************************************************************
 * @brief  标记当前命令处理结束后需要执行系统复位
 * @param  reason 复位原因
 * @return none
 ******************************************************************************/
static void ttc_cmd_schedule_reset(T_SW_RESET_REASON reason)
{
    reset_pending = true;
    reset_reason = reason;
}

/*******************************************************************************
 * @brief  在 AT 响应发送完成后执行挂起的系统复位
 * @return none
 ******************************************************************************/
static void ttc_cmd_run_pending_reset(void)
{
    if (!reset_pending) {
        return;
    }

    reset_pending = false;
    ttc_cmd_system_reset(reset_reason);
}

static void ttc_cmd_auto_save(uint8_t cmdId)
{
    if (cmdId == CMD_ID_UART_CFG) {
        ttc_uart_save_config();
    } else {
        ttc_ble_save_config();
    }
}

/*******************************************************************************
 * @brief  通过命令名从命令表中查找索引
 * @param  cmdLen 命令名称长度
 * @param  pCmd   命令名称指针, 不包含 "AT"
 * @return >=0 为命令表索引, <0 表示未找到
 ******************************************************************************/
static int16_t ttcCmd_searchIdxByName(int8_t cmdLen, uint8_t *pCmd)
{
    uint16_t i;

    for (i = 0; i < ttcCmd.cmdTableLen; i++) {
        if (cmdLen == (int8_t)ttcCmdTable[i].cmdSize) {
            if (cmdLen == 0 || strncmp((const char *)pCmd, ttcCmdTable[i].pCmdName, (size_t)cmdLen) == 0) {
                return (int16_t)i;
            }
        }
    }

    return -1;
}

/*******************************************************************************
 * @brief  从 UART 数据流中识别一条完整 AT 命令
 * @param  pInData 输入数据
 * @param  inLen   输入长度
 * @return 0=找到完整 AT 命令, 负数=格式不完整或非法
 ******************************************************************************/
static int8_t ttcCmd_getAtCmdLen(uint8_t *pInData, uint16_t inLen)
{
    uint8_t currData = 0x00;
    uint8_t lastData = 0x00;
    uint16_t totalLen = 0x00;

    ttcCmd.recData.dataLen = 0;
    ttcCmd.recData.totalLen = 0;
    ttcCmd.recData.nameLen = -1;
    ttcCmd.recData.cmdType = 0;

    if (pInData == NULL || inLen < 4U || inLen > CMD_MAX_RX_DATA) {
        return -1;
    }

    if (pInData[0] != 'A' || pInData[1] != 'T') {
        return -2;
    }

    pInData += 2;
    totalLen += 2;

    while (totalLen < inLen) {
        totalLen++;
        lastData = currData;
        currData = *pInData++;

        if (ttcCmd.recData.cmdType == 0U) {
            if (lastData == '\r' && currData == '\n') {
                ttcCmd.recData.cmdType = EXECUTE;
                ttcCmd.recData.nameLen = (int8_t)(totalLen - 4U);
                ttcCmd.recData.totalLen = totalLen;
                ttcCmd.recData.dataLen = 0;
                return 0;
            } else if (lastData == '=') {
                ttcCmd.recData.nameLen = (int8_t)(totalLen - 4U);
                ttcCmd.recData.cmdType = (currData == '?') ? READ : WRITE;
            }
        }

        if (lastData == '\r' && currData == '\n') {
            ttcCmd.recData.totalLen = totalLen;

            if (ttcCmd.recData.cmdType == WRITE) {
                ttcCmd.recData.dataLen = (uint16_t)(totalLen - (uint16_t)ttcCmd.recData.nameLen - 5U);
            } else {
                ttcCmd.recData.dataLen = 0;
            }

            return 0;
        }
    }

    return -3;
}

/*******************************************************************************
 * FUNCTIONS
 */
/*******************************************************************************
 * @brief  初始化命令模块对象和收发缓冲区
 * @return none
 ******************************************************************************/
void ttcCmd_init(void)
{
    memset(&ttcCmd, 0, sizeof(ttcCmd));
    memset(ttc_cmd_tx_buffer, 0, sizeof(ttc_cmd_tx_buffer));
    memset(ttc_cmd_rsp_buffer, 0, sizeof(ttc_cmd_rsp_buffer));

    ttcCmd.cmdTableLen = (uint16_t)ARRAY_SIZE(ttcCmdTable);
    ttcCmd.pBuffData = ttc_cmd_tx_buffer;
    ttcCmd.rspData.pData = ttc_cmd_rsp_buffer;

    tx_power_idx = ttcBle.txPower;
    reset_pending = false;
}

/*******************************************************************************
 * @brief  通过命令 ID 查找命令表索引
 * @param  cmdId 命令 ID
 * @return >=0 为命令表索引, <0 表示未找到
 ******************************************************************************/
int16_t ttcCmd_searchIdxByCmdId(uint8_t cmdId)
{
    uint16_t i;

    for (i = 0; i < ttcCmd.cmdTableLen; i++) {
        if (ttcCmdTable[i].cmdId == cmdId) {
            return (int16_t)i;
        }
    }

    return -1;
}

/*******************************************************************************
 * @brief  统一发送 UART AT 响应和主动上报
 * @param  format 数据格式或连接索引
 * @param  result 响应类型或主动上报类型
 * @return 0
 ******************************************************************************/
uint8_t ttcCmd_atRsp(uint8_t format, uint8_t result)
{
    uint16_t rspLen = 0;
    (void)format;

    if (result == CMD_RET_NO_RESPOND) {
        return 0;
    }

    if (result == CMD_RET_RESPOND_OK) {
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "AT+OK\r\n");

        if (ttcCmd.rspData.dataSize > 0U && ttcCmd.rspData.pData != NULL) {
            memcpy(ttcCmd.pBuffData + rspLen, ttcCmd.rspData.pData, ttcCmd.rspData.dataSize);
            rspLen += ttcCmd.rspData.dataSize;
            ttcCmd.pBuffData[rspLen++] = '\r';
            ttcCmd.pBuffData[rspLen++] = '\n';
        }
    } else if (result <= CMD_RET_ERR_MAX_SIZE) {
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "AT+ERR=%u\r\n", result);
    } else if (result == AT_RSP_CONN_SUCCESS) {
#if CONFIG_BLE_MAX_CONNS > 1
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "AT+CON=SUCCESS#%u\r\n", format);
#else
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "AT+CON=SUCCESS\r\n");
#endif
    } else if (result == AT_RSP_CONN_STOP) {
#if CONFIG_BLE_MAX_CONNS > 1
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "AT+CON=STOP#%u\r\n", format);
#else
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "AT+CON=STOP\r\n");
#endif
    } else if (result == AT_RSP_TC_DATA_CHANNEL) {
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "AT+DCH=%u\r\n", ttcBle.bleDataRxChan);
    } else if (result == AT_RSP_SYS_INFO) {
        ttcCmd_getSysInfo(ttcCmd.pBuffData, &rspLen);
        ttcCmd.pBuffData[rspLen++] = '\r';
        ttcCmd.pBuffData[rspLen++] = '\n';
    } else if (result == AT_RSP_POWERON_INFO) {
        rspLen = (uint16_t)sprintf((char *)ttcCmd.pBuffData, "+RESET\r\n");
        ttcCmd_getSysInfo(ttcCmd.pBuffData + rspLen, &rspLen);
        rspLen = (uint16_t)strlen((char *)ttcCmd.pBuffData);
        ttcCmd.pBuffData[rspLen++] = '\r';
        ttcCmd.pBuffData[rspLen++] = '\n';
    }

    if (rspLen > 0U) {
        ttc_uart_send(ttcCmd.pBuffData, rspLen);
    }

    ttcCmd.rspData.dataSize = 0;
    return 0;
}

/*******************************************************************************
 * @brief  生成系统信息字符串
 * @param  output    输出缓冲区
 * @param  outputLen 输出长度
 * @return none
 ******************************************************************************/
void ttcCmd_getSysInfo(uint8_t *output, uint16_t *outputLen)
{
    if (output == NULL || outputLen == NULL) {
        return;
    }

    *outputLen = (uint16_t)sprintf((char *)output,
                                   "IC:4ID,ConNum:%d,MTU:%d,Role: S,V%d.%d,%d-%d-%d",
                                   CONFIG_BLE_MAX_CONNS,
                                   248,
                                   (TTC_BLE_SW_VER_HEX >> 8) & 0xFF,
                                   TTC_BLE_SW_VER_HEX & 0xFF,
                                   TTC_DEV_INF_SN_YEAR,
                                   TTC_DEV_INF_SN_MONTH,
                                   TTC_DEV_INF_SN_DAY);
}

/*******************************************************************************
 * @brief  将 AT 功率索引转换为实际 dBm 值
 * @param  idx 功率索引 0~15
 * @return 实际发射功率
 ******************************************************************************/
int8_t ttcCmd_idxToTxPower(uint8_t idx)
{
    int8_t power = 5;

    switch (idx) {
    case 0:  power = -20; break;
    case 1:  power = -16; break;
    case 2:  power = -16; break;
    case 3:  power = -12; break;
    case 4:  power = -8;  break;
    case 5:  power = -4;  break;
    case 6:  power = -4;  break;
    case 7:  power = 0;   break;
    case 8:  power = 1;   break;
    case 9:  power = 2;   break;
    case 10: power = 3;   break;
    case 11: power = 4;   break;
    case 12: power = 5;   break;
    case 13: power = 6;   break;
    case 14: power = 7;   break;
    case 15: power = 8;   break;
    default: break;
    }

    return power;
}

/*******************************************************************************
 * @brief  统一命令业务回调, 文本 UART 和 APP 二进制命令共用
 * @param  idx         命令表索引
 * @param  cmdType     命令类型 READ/WRITE/EXECUTE
 * @param  cmdSource   命令来源 UART/APP
 * @param  pInData     输入参数
 * @param  inDataLen   输入参数长度
 * @param  pOutData    输出缓冲区
 * @param  pOutDataLen 输入为缓冲区大小, 输出为实际长度
 * @return 命令返回码
 ******************************************************************************/
int ttcCmd_CallBack(uint8_t idx, uint8_t cmdType, cmdSrc_t cmdSource,
                    uint8_t *pInData, uint16_t inDataLen,
                    uint8_t *pOutData, uint16_t *pOutDataLen)
{
    uint32_t value32 = 0;
    uint16_t value16 = 0;
    uint8_t value8 = 0;
    uint8_t mac[6];
    uint8_t conn_state[TTC_BLE_MAX_CONNS];
    uint8_t conn_num;
    uint16_t outMax = (pOutDataLen != NULL) ? *pOutDataLen : 0U;
    int status = CMD_RET_RESPOND_OK;

    if (pOutDataLen == NULL || (outMax > 0U && pOutData == NULL)) {
        return CMD_RET_ERR_PARA;
    }

    switch (ttcCmdTable[idx].cmdId) {
    case CMD_ID_TEST:
        break;

    case CMD_ID_VERSION:
        if (cmdSource == CMD_SRC_UART) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_write_ascii(pOutData, pOutDataLen, "%04X", TTC_BLE_SW_VER_HEX));
        } else {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u16(false, TTC_BLE_SW_VER_HEX, pOutData, pOutDataLen));
        }
        break;

    case CMD_ID_DEVID:
        ttc_ble_get_mac(mac);
        if (cmdSource == CMD_SRC_UART) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_write_ascii(pOutData, pOutDataLen, "%02X%02X%02X%02X%02X%02X",
                                     mac[5], mac[4], mac[3], mac[2], mac[1], mac[0]));
        } else {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_copy_bytes(mac, sizeof(mac), pOutData, pOutDataLen));
        }
        break;

    case CMD_ID_SYS_INFO:
        if (cmdSource == CMD_SRC_UART || cmdSource == CMD_SRC_APP) {
            status = CMD_RET_RESPOND_OK;
            ttcCmd_getSysInfo(pOutData, pOutDataLen);
        } else {
            status = CMD_RET_ERR_MODE;
        }
        break;

    case CMD_ID_TX_POWER:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(cmdSource == CMD_SRC_UART, tx_power_idx,
                                   pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value8 = (uint8_t)value32;
            } else {
                if (inDataLen != 1U) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value8 = pInData[0];
            }

            if (value8 > 15U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            tx_power_idx = value8;
            ttcBle.txPower = value8;
            ttc_ble_set_tx_power(value8);
            ttc_ble_adv_init();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_BLE_NAME:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_copy_bytes(ttcBle.devName,
                                    (uint16_t)strlen((char *)ttcBle.devName),
                                    pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            while (inDataLen > 0U &&
                   (pInData[inDataLen - 1U] == '\r' || pInData[inDataLen - 1U] == '\n')) {
                inDataLen--;
            }

            if (inDataLen == 0U || inDataLen >= sizeof(ttcBle.devName)) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            memcpy(ttcBle.devName, pInData, inDataLen);
            ttcBle.devName[inDataLen] = '\0';
            ttc_ble_adv_init();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_ADV_STATE:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(cmdSource == CMD_SRC_UART, ttcBle.advEnable,
                                   pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value8 = (uint8_t)value32;
            } else {
                if (inDataLen != 1U) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value8 = pInData[0];
            }

            if (value8 > 1U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            ttc_ble_adv_enable(value8);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_ADV_INTERVAL:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u16(cmdSource == CMD_SRC_UART, ttcBle.advInterval,
                                    pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value16 = (uint16_t)value32;
            } else {
                if (inDataLen != sizeof(uint16_t)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value16 = ttc_util_load_u16(pInData);
            }

            if (value16 < 32U || value16 > 48000U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            ttcBle.advInterval = value16;
            ttc_ble_adv_init();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_CON_INTERVAL:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u16(cmdSource == CMD_SRC_UART, ttcBle.conInterval,
                                    pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value16 = (uint16_t)value32;
            } else {
                if (inDataLen != sizeof(uint16_t)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value16 = ttc_util_load_u16(pInData);
            }

            if (value16 < 16U || value16 > 3200U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            ttcBle.conInterval = value16;
            ttc_ble_sync_conn_param();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_SLAVE_LATENCY:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u16(cmdSource == CMD_SRC_UART, ttcBle.slaveLatency,
                                    pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value16 = (uint16_t)value32;
            } else {
                if (inDataLen != sizeof(uint16_t)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value16 = ttc_util_load_u16(pInData);
            }

            ttcBle.slaveLatency = value16;
            ttc_ble_sync_conn_param();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_CON_TIMEOUT:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u16(cmdSource == CMD_SRC_UART, ttcBle.conTimeout,
                                    pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value16 = (uint16_t)value32;
            } else {
                if (inDataLen != sizeof(uint16_t)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value16 = ttc_util_load_u16(pInData);
            }

            ttcBle.conTimeout = value16;
            ttc_ble_sync_conn_param();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_PARA_TIMEOUT:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(cmdSource == CMD_SRC_UART, ttcBle.paraTimeout,
                                   pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value8 = (uint8_t)value32;
            } else {
                if (inDataLen != 1U) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value8 = pInData[0];
            }

            ttcBle.paraTimeout = value8;
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_CON_STATE:
        if (cmdType != READ) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        if (cmdSource == CMD_SRC_UART) {
            conn_num = ttc_ble_get_conn_num(TTC_BLE_ROLE_ALL);
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(true, conn_num, pOutData, pOutDataLen));
        } else {
            if (*pOutDataLen < TTC_BLE_MAX_CONNS) {
                status = CMD_RET_ERR_LEN_OVER;
                break;
            }

            for (conn_num = 0; conn_num < TTC_BLE_MAX_CONNS; conn_num++) {
                conn_state[conn_num] =
                    (ttcBle.connList[conn_num].connHandle != TTC_BLE_CONNHANDLE_INVALID) ? 1U : 0U;
            }

            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_copy_bytes(conn_state, TTC_BLE_MAX_CONNS, pOutData, pOutDataLen));
        }
        break;

    case CMD_ID_CON_NUM:
        if (cmdType != READ) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        conn_num = ttc_ble_get_conn_num(TTC_BLE_ROLE_ALL);
        status = TTC_CMD_STATUS_FROM_UTIL(
            ttc_util_format_u8(cmdSource == CMD_SRC_UART, conn_num, pOutData, pOutDataLen));
        break;

    case CMD_ID_CON_DIS:
        if (cmdType != WRITE) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        if (cmdSource == CMD_SRC_UART) {
            if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                status = CMD_RET_ERR_PARA;
                break;
            }
            value8 = (uint8_t)value32;
        } else {
            if (inDataLen != 1U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }
            value8 = pInData[0];
        }

        if (value8 >= TTC_BLE_MAX_CONNS) {
            status = CMD_RET_ERR_PARA_RANGE;
            break;
        }

        ttc_ble_disconnect(value8);
        break;

    case CMD_ID_CON_DISA:
        if (cmdType != EXECUTE) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        ttc_ble_disconnect_all();
        break;

    case CMD_ID_DCH:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(cmdSource == CMD_SRC_UART, ttcBle.bleDataTxChan,
                                   pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value8 = (uint8_t)value32;
            } else {
                if (inDataLen != 1U) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value8 = pInData[0];
            }

            if (value8 >= TTC_BLE_MAX_CONNS) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            ttcBle.bleDataTxChan = value8;
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_PAIR_MODE:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(cmdSource == CMD_SRC_UART, ttcBle.pairMode,
                                   pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value8 = (uint8_t)value32;
            } else {
                if (inDataLen != 1U) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value8 = pInData[0];
            }

            if (value8 > 2U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            ttcBle.pairMode = value8;
            ttc_ble_set_pair_mode();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_PAIR_CODE:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u32(cmdSource == CMD_SRC_UART, ttcBle.pairCode,
                                    pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
            } else {
                if (inDataLen != sizeof(uint32_t)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value32 = ttc_util_load_u32(pInData);
            }

            if (value32 > 999999UL) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            ttcBle.pairCode = value32;
            ttc_ble_set_pair_mode();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_ADV_MFR_SPC:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_hex_bytes(cmdSource == CMD_SRC_UART, ttcBle.advMfrSpc,
                                          ttcBle.advMfrSpcLen, pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                int16_t binLen = ttc_util_hex_to_bytes(pInData, inDataLen, ttcBle.advMfrSpc,
                                                       sizeof(ttcBle.advMfrSpc));
                if (binLen <= 0) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                ttcBle.advMfrSpcLen = (uint8_t)binLen;
            } else {
                if (inDataLen == 0U || inDataLen > sizeof(ttcBle.advMfrSpc)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                memcpy(ttcBle.advMfrSpc, pInData, inDataLen);
                ttcBle.advMfrSpcLen = (uint8_t)inDataLen;
            }

            ttcBle.advFullDataLen = 0;
            ttc_ble_adv_init();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_ADV_DATA:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_hex_bytes(cmdSource == CMD_SRC_UART, ttcBle.advFullData,
                                          ttcBle.advFullDataLen, pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                int16_t binLen = ttc_util_hex_to_bytes(pInData, inDataLen, ttcBle.advFullData,
                                                       sizeof(ttcBle.advFullData));
                if (binLen <= 0) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                ttcBle.advFullDataLen = (uint8_t)binLen;
            } else {
                if (inDataLen == 0U || inDataLen > sizeof(ttcBle.advFullData)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                memcpy(ttcBle.advFullData, pInData, inDataLen);
                ttcBle.advFullDataLen = (uint8_t)inDataLen;
            }

            ttcBle.advMfrSpcLen = 0;
            ttc_ble_adv_init();
            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_IO_OUT:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_hex_u32(cmdSource == CMD_SRC_UART, ttc_gpio_get_level_mask(),
                                        pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 16, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
            } else {
                if (inDataLen != sizeof(uint32_t)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value32 = ttc_util_load_u32(pInData);
            }

            ttc_gpio_set_level_mask(value32);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_IO_DIR:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_hex_u32(cmdSource == CMD_SRC_UART, ttc_gpio_get_dir_mask(),
                                        pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 16, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
            } else {
                if (inDataLen != sizeof(uint32_t)) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value32 = ttc_util_load_u32(pInData);
            }

            ttc_gpio_set_dir_mask(value32);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_FUNSTATE0:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(cmdSource == CMD_SRC_UART, ttcBle.funState0,
                                   pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value8 = (uint8_t)value32;
            } else {
                if (inDataLen != 1U) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value8 = pInData[0];
            }

            if (value8 > 2U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            if (ttc_oscillator_test(value8) != 0U) {
                status = CMD_RET_ERR_API_ERROR;
                break;
            }

            ttcBle.funState0 = value8;
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_FUNSTATE1:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_format_u8(cmdSource == CMD_SRC_UART, ttcBle.funState1,
                                   pOutData, pOutDataLen));
        } else if (cmdType == WRITE) {
            if (cmdSource == CMD_SRC_UART) {
                if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                    status = CMD_RET_ERR_PARA;
                    break;
                }
                value8 = (uint8_t)value32;
            } else {
                if (inDataLen != 1U) {
                    status = CMD_RET_ERR_PARA_RANGE;
                    break;
                }
                value8 = pInData[0];
            }

            ttcBle.funState1 = value8;
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    case CMD_ID_RESTORE:
        if (cmdType != EXECUTE) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        ttc_factory_restore();
        ttc_cmd_schedule_reset(RESET_REASON_FACTORY_RESET);
        break;

    case CMD_ID_USER_SAVE:
        if (cmdType != EXECUTE) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        ttc_ble_save_config();
        ttc_uart_save_config();
        break;

    case CMD_ID_SOFT_RST:
        if (cmdType != EXECUTE && cmdType != WRITE) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        ttc_cmd_schedule_reset(UART_CMD_RESET);
        break;

#if CONFIG_PTM_TEST_AT
    case CMD_ID_PTM_MODE:
        if (cmdType != WRITE) {
            status = CMD_RET_ERR_NO_ATTR;
            break;
        }

        if (cmdSource == CMD_SRC_UART) {
            if (!ttc_util_parse_text_u32(pInData, inDataLen, 10, &value32)) {
                status = CMD_RET_ERR_PARA;
                break;
            }
            value8 = (uint8_t)value32;
        } else {
            if (inDataLen != 1U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }
            value8 = pInData[0];
        }

        ttc_ptm_handle_at_cmd(value8);
        break;
#endif

    case CMD_ID_UART_CFG:
        if (cmdType == READ) {
            status = TTC_CMD_STATUS_FROM_UTIL(
                ttc_util_write_ascii(pOutData, pOutDataLen, "%lu,%u,%u,%u",
                                     (unsigned long)ttcUart.baudrate,
                                     (unsigned int)ttcUart.wordLen,
                                     (unsigned int)ttcUart.stopBits,
                                     (unsigned int)ttcUart.parity));
        } else if (cmdType == WRITE) {
            if (cmdSource != CMD_SRC_UART) {
                status = CMD_RET_ERR_MODE;
                break;
            }

            uint32_t params[4];
            uint8_t param_count = 0;
            const uint8_t *p = pInData;
            uint16_t remaining = inDataLen;
            uint16_t seg_len;

            while (remaining > 0U && param_count < 4U) {
                seg_len = 0;
                while (seg_len < remaining && p[seg_len] != ',') {
                    seg_len++;
                }

                if (seg_len == 0U || !ttc_util_parse_text_u32(p, seg_len, 10, &params[param_count])) {
                    break;
                }
                param_count++;

                if (seg_len < remaining) {
                    seg_len++;
                    p += seg_len;
                    remaining -= seg_len;
                } else {
                    break;
                }
            }

            if (param_count != 4U) {
                status = CMD_RET_ERR_PARA;
                break;
            }

            if (params[0] == 0U ||
                (params[1] != 2U && params[1] != 3U) ||
                params[2] > 1U || params[3] > 4U) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            if (!ttc_uart_reconfig(params[0],
                                      (uint8_t)params[1],
                                      (uint8_t)params[2],
                                      (uint8_t)params[3])) {
                status = CMD_RET_ERR_PARA_RANGE;
                break;
            }

            ttc_cmd_auto_save(ttcCmdTable[idx].cmdId);
        } else {
            status = CMD_RET_ERR_NO_ATTR;
        }
        break;

    default:
        status = CMD_RET_ERR_CMD_UNKNOWN;
        break;
    }

    if (status != CMD_RET_RESPOND_OK || (cmdType != READ && ttcCmdTable[idx].cmdId != CMD_ID_SYS_INFO)) {
        *pOutDataLen = 0;
    }

    return status;
}

/*******************************************************************************
 * @brief  调用统一命令回调并缓存本次响应数据
 * @param  cmdIdx     命令表索引
 * @param  cmdSource  命令来源 UART/APP
 * @param  cmdType    命令类型 READ/WRITE/EXECUTE
 * @param  pCmdData   命令数据
 * @param  cmdDataLen 命令数据长度
 * @return none
 ******************************************************************************/
void ttcCmd_cmdHandler(uint8_t cmdIdx, cmdSrc_t cmdSource, uint8_t cmdType,
                       uint8_t *pCmdData, uint16_t cmdDataLen)
{
    uint16_t outLen = (uint16_t)sizeof(ttc_cmd_rsp_buffer);

    ttcCmd.rspData.pData = ttc_cmd_rsp_buffer;
    ttcCmd.rspData.dataSize = 0;
    ttcCmd.rspData.result = (uint8_t)ttcCmd_CallBack(cmdIdx, cmdType, cmdSource,
                                                     pCmdData, cmdDataLen,
                                                     ttc_cmd_rsp_buffer, &outLen);
    ttcCmd.rspData.dataSize = outLen;
}

/*******************************************************************************
 * @brief  解析并执行一条 UART AT 命令
 * @param  pData 输入数据
 * @param  size  输入长度
 * @return 成功返回本次消费的 AT 命令总长度, 失败返回负数
 ******************************************************************************/
int ttcCmd_atDecode(uint8_t *pData, size_t size)
{
    int16_t cmdIdx;
    int8_t findRet;

    if (pData == NULL || size < 4U) {
        return -1;
    }

    findRet = ttcCmd_getAtCmdLen(pData, (uint16_t)size);
    ttcCmd.rspData.result = CMD_RET_NO_RESPOND;
    ttcCmd.rspData.dataSize = 0;

    if (findRet < 0 || ttcCmd.recData.totalLen == 0U ||
        ttcCmd.recData.cmdType == 0U || ttcCmd.recData.nameLen < 0) {
        return -1;
    }

    if (ttcCmd.recData.dataLen > CMD_MAX_RX_DATA) {
        ttcCmd.rspData.result = CMD_RET_ERR_LEN_OVER;
        ttcCmd_atRsp(HEX, ttcCmd.rspData.result);
        return ttcCmd.recData.totalLen;
    }

    cmdIdx = ttcCmd_searchIdxByName(ttcCmd.recData.nameLen, &pData[2]);
    if (cmdIdx < 0 || cmdIdx >= (int16_t)ttcCmd.cmdTableLen) {
        ttcCmd.rspData.result = CMD_RET_ERR_CMD_UNKNOWN;
        ttcCmd_atRsp(HEX, ttcCmd.rspData.result);
        return ttcCmd.recData.totalLen;
    }

    ttcCmd_cmdHandler((uint8_t)cmdIdx, CMD_SRC_UART, ttcCmd.recData.cmdType,
                      &pData[ttcCmd.recData.nameLen + 3], ttcCmd.recData.dataLen);
    ttcCmd_atRsp(ttcCmdTable[cmdIdx].cmdFormat, ttcCmd.rspData.result);
    return ttcCmd.recData.totalLen;
}

/*******************************************************************************
 * @brief  命令后台处理
 * @return none
 ******************************************************************************/
void ttc_cmd_process(void)
{
    uint32_t timeout;

    if (!reset_pending) {
        return;
    }

    /* 复位前尽量等待 UART AT 响应发完，避免主机收不到结果。 */
    timeout = 200000U;
    while (ttc_uart_is_sending() && timeout-- > 0U) {
    }

    ttc_cmd_run_pending_reset();
}
