/******************************************************************************

@file  app_broadcaster.c

@brief PAwR advertiser validation application based on the basic_ble broadcaster.

******************************************************************************/

#if defined( HOST_CONFIG ) && ( HOST_CONFIG & ( BROADCASTER_CFG ) )

#include <string.h>
#include "ti_ble_config.h"
#include "ti/ble/app_util/framework/bleapputil_api.h"
#include "ti/ble/app_util/menu/menu_module.h"
#include "ti/ble/host/gap/gap.h"
#include "ti/ble/host/gap/gap_advertiser.h"
#include <app_main.h>
#include <FreeRTOS.h>
#include <task.h>

#define PAWR_ADV_SID                 1
#define PAWR_PERIODIC_INTERVAL       800     /* PAwR 周期广播间隔：1000 ms，单位为 1.25 ms。 */
#define PAWR_EXT_ADV_INTERVAL        8000    /* 扩展广播入口间隔：5000 ms，单位为 0.625 ms，仅用于发现和同步入口。 */
#define PAWR_NUM_SUBEVENTS           1
#define PAWR_SUBEVENT_INTERVAL       20
#define PAWR_RESPONSE_SLOT_DELAY     16
#define PAWR_RESPONSE_SLOT_SPACING   8
#define PAWR_RESPONSE_SLOTS          1
#define PAWR_UART_LOG_ENABLE         1       /* 串口日志开关：1=打开日志，0=关闭 PAwR 高频日志，便于测试功耗。 */

#if PAWR_UART_LOG_ENABLE
#define PAWR_LOG(...)                MenuModule_printf(__VA_ARGS__)
#else
#define PAWR_LOG(...)                do { } while(0)
#endif

#define PAWR_POWER_TEST_MODE_PAWR_RESPONSE 1  /* 完整 PAwR 模式：打开 Response Slot，等待 Scanner 回传。 */
#define PAWR_POWER_TEST_MODE_PERIODIC_ONLY 0  /* 功耗测试模式：只发普通周期广播，不打开 Response Slot。 */

#if ((PAWR_POWER_TEST_MODE_PAWR_RESPONSE + PAWR_POWER_TEST_MODE_PERIODIC_ONLY) != 1)
#error "PAwR power test mode must select exactly one mode."
#endif

void Broadcaster_AdvEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData);
#if PAWR_POWER_TEST_MODE_PAWR_RESPONSE
static void Broadcaster_PAwRPeriodicEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData);
static bStatus_t Broadcaster_configurePAwR(uint8 advHandle);
static bStatus_t Broadcaster_setSubeventData(uint8 advHandle, uint8 subeventStart, uint8 subeventCount);
#else
static bStatus_t Broadcaster_configurePeriodicOnly(uint8 advHandle);
#endif

BLEAppUtil_EventHandler_t broadcasterAdvHandler =
{
    .handlerType    = BLEAPPUTIL_GAP_ADV_TYPE,
    .pEventHandler  = Broadcaster_AdvEventHandler,
    .eventMask      = BLEAPPUTIL_ADV_START_AFTER_ENABLE |
                      BLEAPPUTIL_ADV_END_AFTER_DISABLE
};

#if PAWR_POWER_TEST_MODE_PAWR_RESPONSE
static BLEAppUtil_EventHandler_t broadcasterPAwRPeriodicHandler =
{
    .handlerType    = BLEAPPUTIL_GAP_PERIODIC_TYPE,
    .pEventHandler  = Broadcaster_PAwRPeriodicEventHandler,
    .eventMask      = BLEAPPUTIL_ADV_PERIODIC_ADV_SUBEVENT_DATA_REQ_EVENT |
                      BLEAPPUTIL_ADV_PERIODIC_ADV_RSP_HDR_REPORT_EVENT
};
#endif

uint8 broadcasterAdvHandle_1;

/* 周期广播发送统计：每周期广播事件触发一次 subevent 数据请求，1 次 = 1 包发送。 */
static uint32_t pawrTxCount = 0;
static uint32_t pawrTxStartTick = 0;

static uint8_t pawrAdvData[] =
{
    0x02, GAP_ADTYPE_FLAGS, GAP_ADTYPE_FLAGS_BREDR_NOT_SUPPORTED,
    0x10, GAP_ADTYPE_LOCAL_NAME_COMPLETE,
    'P', 'A', 'w', 'R', ' ', 'A', 'd', 'v', 'e', 'r', 't', 'i', 's', 'e', 'r'
};

#if PAWR_POWER_TEST_MODE_PERIODIC_ONLY
static uint8_t periodicOnlyData[] =
{
    'A', 'D', 'V', 0x00
};
#endif

static BLEAppUtil_AdvParams_t pawrAdvParams =
{
    .eventProps = 0,
    .primIntMin = PAWR_EXT_ADV_INTERVAL,
    .primIntMax = PAWR_EXT_ADV_INTERVAL,
    .primChanMap = BLEAPPUTIL_ADV_CHAN_ALL,
    .peerAddrType = BLEAPPUTIL_PEER_ADDRTYPE_PUBLIC_OR_PUBLIC_ID,
    .peerAddr = { 0, 0, 0, 0, 0, 0 },
    .filterPolicy = BLEAPPUTIL_ADV_AL_POLICY_ANY_REQ,
    .txPower = BLEAPPUTIL_ADV_TX_POWER_NO_PREFERENCE,
    .primPhy = BLEAPPUTIL_ADV_PRIM_PHY_1_MBPS,
    .secPhy = BLEAPPUTIL_ADV_SEC_PHY_1_MBPS,
    .sid = PAWR_ADV_SID,
    .zeroDelay = 0
};

const BLEAppUtil_AdvInit_t broadcasterInitAdvSet1 =
{
    .advDataLen        = sizeof(pawrAdvData),
    .advData           = pawrAdvData,
    .scanRespDataLen   = 0,
    .scanRespData      = NULL,
    .advParam          = &pawrAdvParams
};

const BLEAppUtil_AdvStart_t broadcasterStartAdvSet1 =
{
    .enableOptions       = GAP_ADV_ENABLE_OPTIONS_USE_MAX,
    .durationOrMaxEvents = 0
};

void Broadcaster_AdvEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData)
{
    switch(event)
    {
        case BLEAPPUTIL_ADV_START_AFTER_ENABLE:
        {
            PAWR_LOG(APP_MENU_ADV_EVENT, 0, "Adv status: Started - handle: %d",
                     ((BLEAppUtil_AdvEventData_t *)pMsgData)->pBuf->advHandle);
            break;
        }

        case BLEAPPUTIL_ADV_END_AFTER_DISABLE:
        {
            PAWR_LOG(APP_MENU_ADV_EVENT, 0, "Adv status: Ended - handle: %d",
                     ((BLEAppUtil_AdvEventData_t *)pMsgData)->pBuf->advHandle);
            break;
        }

        default:
            break;
    }
}

#if PAWR_POWER_TEST_MODE_PAWR_RESPONSE
static bStatus_t Broadcaster_configurePAwR(uint8 advHandle)
{
    GapAdv_periodicAdvParams_t periodicParams =
    {
        .periodicAdvIntervalMin = PAWR_PERIODIC_INTERVAL,
        .periodicAdvIntervalMax = PAWR_PERIODIC_INTERVAL,
        .periodicAdvProp = GAPADV_PERIODIC_ADV_DISABLE_TX_POWER
    };
    GapAdv_PAwRParams_t pawrParams =
    {
        .numSubevents = PAWR_NUM_SUBEVENTS,
        .subeventInterval = PAWR_SUBEVENT_INTERVAL,
        .responseSlotDelay = PAWR_RESPONSE_SLOT_DELAY,
        .responseSlotSpacing = PAWR_RESPONSE_SLOT_SPACING,
        .numOfResponseSlots = PAWR_RESPONSE_SLOTS
    };

    bStatus_t status = GapAdv_SetPeriodicAdvParamsV2(advHandle, &periodicParams, &pawrParams);
    PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR advertiser params status: %d", status);
    return status;
}
#else
static bStatus_t Broadcaster_configurePeriodicOnly(uint8 advHandle)
{
    GapAdv_periodicAdvParams_t periodicParams =
    {
        .periodicAdvIntervalMin = PAWR_PERIODIC_INTERVAL,
        .periodicAdvIntervalMax = PAWR_PERIODIC_INTERVAL,
        .periodicAdvProp = GAPADV_PERIODIC_ADV_DISABLE_TX_POWER
    };
    GapAdv_periodicAdvData_t periodicDataParams =
    {
        .operation = GAPADV_PERIODIC_ADV_DATA_COMPLETE,
        .dataLength = sizeof(periodicOnlyData),
        .pData = periodicOnlyData
    };

    bStatus_t status = GapAdv_SetPeriodicAdvParams(advHandle, &periodicParams);
    if(status != SUCCESS)
    {
        PAWR_LOG(APP_MENU_ADV_EVENT, 0, "Periodic advertiser params status: %d", status);
        return status;
    }

    status = GapAdv_SetPeriodicAdvData(advHandle, &periodicDataParams);
    PAWR_LOG(APP_MENU_ADV_EVENT, 0, "Periodic advertiser data status: %d", status);
    return status;
}
#endif

#if PAWR_POWER_TEST_MODE_PAWR_RESPONSE
static bStatus_t Broadcaster_setSubeventData(uint8 advHandle, uint8 subeventStart, uint8 subeventCount)
{
    static uint8_t subeventData[16];
    static uint8_t counter = 0;
    const char payloadPrefix[] = "ADV";
    uint8_t payloadLen = sizeof(payloadPrefix);

    (void)subeventCount;
    subeventData[0] = subeventStart;
    subeventData[1] = 0;
    subeventData[2] = PAWR_RESPONSE_SLOTS;
    subeventData[3] = payloadLen;
    memcpy(&subeventData[4], payloadPrefix, payloadLen - 1);
    subeventData[4 + payloadLen - 1] = counter++;

    GapAdv_padvSubEvtData_t params =
    {
        .advHandle = advHandle,
        .numSubEvtWithData = 1,
        .pSubEvtData = subeventData
    };

    bStatus_t status = GapAdv_SetPeriodicAdvSubeventData(&params);

    /* 统计发送次数：该回调每个周期广播事件触发一次，1 事件 = 1 次发送。 */
    pawrTxCount++;
    if (pawrTxStartTick == 0)
    {
        pawrTxStartTick = xTaskGetTickCount();
    }
    uint32_t elapsedSec = (xTaskGetTickCount() - pawrTxStartTick) * portTICK_PERIOD_MS / 1000;

    /* 每 60 个事件（约 60s）打印一次累计发送数。 */
    if ((pawrTxCount % 60) == 0)
    {
        PAWR_LOG(APP_MENU_ADV_EVENT, 0, "[PAwR TX] %lus sent=%lu",
                 (unsigned long)elapsedSec, (unsigned long)pawrTxCount);
    }

    /* 逐条日志降频到每 25 次，避免刷屏淹没汇总行。 */
    if ((pawrTxCount % 25) == 0)
    {
        PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR subevent data: subevent %d status %d", subeventStart, status);
    }
    return status;
}

static void Broadcaster_PAwRPeriodicEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData)
{
    switch(event)
    {
        case BLEAPPUTIL_ADV_PERIODIC_ADV_SUBEVENT_DATA_REQ_EVENT:
        {
            GapAdv_PeriodicAdvASubeventDataRequest_t *pReq = (GapAdv_PeriodicAdvASubeventDataRequest_t *)pMsgData;
            Broadcaster_setSubeventData(pReq->advHandle, pReq->subeventStart, pReq->subeventCount);
            break;
        }

        case BLEAPPUTIL_ADV_PERIODIC_ADV_RSP_HDR_REPORT_EVENT:
        {
            GapAdv_PeriodicAdvAResponseReport_t *pRsp = (GapAdv_PeriodicAdvAResponseReport_t *)pMsgData;
            if ((pawrTxCount % 25) == 0)
            {
                PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR response report: subevent %d responses %d",
                         pRsp->subevent, pRsp->numResponses);
                if ((pRsp->responses != NULL) && (pRsp->numResponses > 0))
                {
                    uint8_t *p = pRsp->responses;
                    PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR response slot %d len %d first 0x%02x",
                             p[3], p[5], (p[5] > 0) ? p[6] : 0);
                }
            }
            break;
        }

        default:
            break;
    }
}
#endif

bStatus_t Broadcaster_start()
{
    bStatus_t status = SUCCESS;

    PAWR_LOG(APP_MENU_ADV_EVENT, 0, "[PAwR] Advertiser boot OK, periodic=%dms extAdv=%dms",
             (int)(PAWR_PERIODIC_INTERVAL * 5 / 4), (int)(PAWR_EXT_ADV_INTERVAL * 5 / 8));

    status = BLEAppUtil_registerEventHandler(&broadcasterAdvHandler);
    if(status != SUCCESS)
    {
        return(status);
    }

#if PAWR_POWER_TEST_MODE_PAWR_RESPONSE
    status = BLEAppUtil_registerEventHandler(&broadcasterPAwRPeriodicHandler);
    if(status != SUCCESS)
    {
        return(status);
    }
#endif

    status = BLEAppUtil_initAdvSet(&broadcasterAdvHandle_1, &broadcasterInitAdvSet1);
    if(status != SUCCESS)
    {
        return(status);
    }

#if PAWR_POWER_TEST_MODE_PAWR_RESPONSE
    status = Broadcaster_configurePAwR(broadcasterAdvHandle_1);
#else
    status = Broadcaster_configurePeriodicOnly(broadcasterAdvHandle_1);
#endif
    if(status != SUCCESS)
    {
        return(status);
    }

    status = BLEAppUtil_advStart(broadcasterAdvHandle_1, &broadcasterStartAdvSet1);
    if(status != SUCCESS)
    {
        return(status);
    }

    status = BLEAppUtil_setPeriodicAdvEnable(1, broadcasterAdvHandle_1);
    PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR periodic advertising enable status: %d", status);

    return(status);
}

#endif // ( HOST_CONFIG & ( BROADCASTER_CFG ) )
