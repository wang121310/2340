/*******************************************************************************
 * @file      ttc_cmd.h
 * @brief     TTC 命令处理
 ******************************************************************************/

#ifndef TTC_CMD_H
#define TTC_CMD_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ttc_config.h"

/*******************************************************************************
 * 常量定义
 ******************************************************************************/
#define CMD_MAX_RX_DATA                 100U
#define CMD_MAX_TX_DATA                 100U
#define CMD_MAX_BUFF                    200U

#define AT_RESULT_OK                    0U
#define AT_RESULT_NO_RESPOND            1U

#define TTC_CMD_OP_READ                 0x01
#define TTC_CMD_OP_WRITE                0x02
#define TTC_CMD_OP_EXEC                 0x04

/*******************************************************************************
 * AT 错误码
 ******************************************************************************/
#define AT_ERR_CMD_UNKNOWN              2
#define AT_ERR_PARA_OVERFLOW            10
#define AT_ERR_PARA_SAVE_FAIL           11
#define AT_ERR_PARA                     12
#define AT_ERR_CACHE_MALLOC             17
#define AT_ERR_MODE                     18
#define AT_ERR_BOND_NUM_FULL            20
#define AT_ERR_NO_ATTR                  21
#define AT_ERR_API_ERROR                22
#define AT_ERR_UNCONNECTED              23
#define AT_ERR_PARA_RANGE               24
#define AT_ERR_ALREADY_DOING            25
#define AT_ERR_CONN_NUM_FULL            26
#define AT_ERR_ALREADY_EXIST            27
#define AT_ERR_NOT_EXIST                28
#define AT_ERR_LEN_OVER                 29

/*******************************************************************************
 * 命令索引
 ******************************************************************************/
typedef enum {
    CMD_ID_TEST = 0,
    CMD_ID_BLE_NAME = 0x0E,
    CMD_ID_CON_INTERVAL = 0x27,
    CMD_ID_ADV_INTERVAL = 0x26,
    CMD_ID_ADV_STATE = 0x29,
    CMD_ID_RSSI_PERIOD = 0x12,
    CMD_ID_RSSI_READ = 0x10,
    CMD_ID_SLAVE_LATENCY = 0x42,
    CMD_ID_CON_TIMEOUT = 0x43,
    CMD_ID_ADV_MFR_SPC = 0x47,
    CMD_ID_CON_STATE = 0x5d,
    CMD_ID_CON_NUM = 0x5f,
    CMD_ID_CON_DIS = 0x5e,
    CMD_ID_CON_DISA = 0x1c,
    CMD_ID_DEVID = 0x11,
    CMD_ID_TX_POWER = 0x24,
    CMD_ID_RX_GAIN = 0x25,
    CMD_ID_UART_CFG = 0x73,
    CMD_ID_VERSION = 0x3d,
    CMD_ID_SOFT_RST = 0x2a,
    CMD_ID_PARA_TIMEOUT = 0x45,
    CMD_ID_IO_OUT = 0x78,
    CMD_ID_IO_DIR = 0x79,
    CMD_ID_DCH = 0x5c,
    CMD_ID_FUNSTATE0 = 0x1d,
    CMD_ID_FUNSTATE1 = 0x1e,
    CMD_ID_SETUP = 0x40,
    CMD_ID_SYS_INFO = 0xa0,
    CMD_ID_USER_SAVE = 0xa1,
    CMD_ID_PAIR_MODE = 0xa2,
    CMD_ID_PAIR_CODE = 0xa3,
    CMD_ID_RESTORE = 0xa4,
    CMD_ID_ADV_DATA = 0xa5,
    CMD_ID_SETUP1 = 0xa6,
#if CONFIG_PTM_TEST_AT
    CMD_ID_PTM_MODE = 0xb0,
#endif
} cmdIdx_t;

/*******************************************************************************
 * 类型定义
 ******************************************************************************/
typedef enum {
    DEC = 1,
    HEX = 2,
    ASCLL = 3,
} cmdFormat_t;

typedef enum {
    READ = 0x01,
    WRITE = 0x02,
    EXECUTE = 0x04,
} cmdAtrr_t;

typedef enum {
    CMD_SRC_UART = 0,
    CMD_SRC_APP = 1,
} cmdSrc_t;

#define CMD_SAVE(val)  .cmdSave = val

typedef enum {
    CMD_RET_NO_RESPOND = 0,
    CMD_RET_RESPOND_OK = 1,
    CMD_RET_ERR_CMD_UNKNOWN = AT_ERR_CMD_UNKNOWN,
    CMD_RET_ERR_PARA_OVERFLOW = AT_ERR_PARA_OVERFLOW,
    CMD_RET_ERR_PARA_SAVE_FAIL = AT_ERR_PARA_SAVE_FAIL,
    CMD_RET_ERR_PARA = AT_ERR_PARA,
    CMD_RET_ERR_CACHE_MALLOC = AT_ERR_CACHE_MALLOC,
    CMD_RET_ERR_MODE = AT_ERR_MODE,
    CMD_RET_ERR_BOND_NUM_FULL = AT_ERR_BOND_NUM_FULL,
    CMD_RET_ERR_NO_ATTR = AT_ERR_NO_ATTR,
    CMD_RET_ERR_API_ERROR = AT_ERR_API_ERROR,
    CMD_RET_ERR_UNCONNECTED = AT_ERR_UNCONNECTED,
    CMD_RET_ERR_PARA_RANGE = AT_ERR_PARA_RANGE,
    CMD_RET_ERR_LEN_OVER = AT_ERR_LEN_OVER,
    CMD_RET_ERR_MAX_SIZE = AT_ERR_LEN_OVER + 1,
    AT_RSP_TC_DATA_CHANNEL,
    AT_RSP_CONN_SUCCESS,
    AT_RSP_CONN_STOP,
    AT_RSP_SYS_INFO,
    AT_RSP_POWERON_INFO,
} atRetState_t;

#define HCI_CMD_PACKET                  0x01
#define HCI_EVT_PACKET                  0x04
#define HCI_LE_RECEIVER_TEST_OPCODE     0x201D
#define HCI_LE_TRANSMITTER_TEST_OPCODE  0x201E
#define HCI_LE_TEST_END_OPCODE          0x201F
#define HCI_LE_ENHANCED_RECEIVER_TEST   0x2033
#define HCI_LE_ENHANCED_TRANSMITTER_TEST 0x2034
#define HCI_EVT_CMD_COMPLETE            0x0E
#define HCI_EVT_CMD_STATUS              0x0F

typedef struct {
    uint8_t cmdId;
    const char *pCmdName;
    uint8_t cmdSize;
    uint8_t cmdAttr;
    uint8_t cmdFormat;
    uint8_t cmdSave;
} ttcCmd_t;

typedef struct {
    uint16_t totalLen;
    int8_t nameLen;
    uint16_t dataLen;
    uint8_t cmdType;
    uint8_t *pData;
} ttcCmdRecData_t;

typedef struct {
    uint8_t result;
    uint16_t dataSize;
    uint8_t *pData;
} ttcCmdRspData_t;

typedef struct {
    ttcCmdRspData_t rspData;
    ttcCmdRecData_t recData;
    uint16_t cmdTableLen;
    uint8_t *pBuffData;
} ttcCmdObject_t;

/*******************************************************************************
 * 外部变量
 ******************************************************************************/
extern ttcCmdObject_t ttcCmd;
extern const ttcCmd_t ttcCmdTable[];

/*******************************************************************************
 * CC2340 风格接口
 ******************************************************************************/
void ttcCmd_init(void);
int16_t ttcCmd_searchIdxByCmdId(uint8_t cmdId);
uint8_t ttcCmd_atRsp(uint8_t format, uint8_t result);
int ttcCmd_atDecode(uint8_t *pData, size_t size);
void ttcCmd_getSysInfo(uint8_t *output, uint16_t *outputLen);
void ttcCmd_cmdHandler(uint8_t cmdIdx, cmdSrc_t cmdSource, uint8_t cmdType,
                       uint8_t *pCmdData, uint16_t cmdDataLen);
int ttcCmd_CallBack(uint8_t idx, uint8_t cmdType, cmdSrc_t cmdSource,
                    uint8_t *pInData, uint16_t inDataLen,
                    uint8_t *pOutData, uint16_t *pOutDataLen);
int8_t ttcCmd_idxToTxPower(uint8_t idx);
void ttc_cmd_process(void);

#ifdef __cplusplus
}
#endif

#endif /* TTC_CMD_H */
