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

#define PAWR_ADV_SID                 1
#define PAWR_PERIODIC_INTERVAL       80      /* PAwR 周期广播间隔：100 ms，单位为 1.25 ms。 */
#define PAWR_NUM_SUBEVENTS           1
#define PAWR_SUBEVENT_INTERVAL       20
#define PAWR_RESPONSE_SLOT_DELAY     16
#define PAWR_RESPONSE_SLOT_SPACING   8
#define PAWR_RESPONSE_SLOTS          1
#define PAWR_UART_LOG_ENABLE         0       /* 串口日志开关：1=打开日志，0=关闭 PAwR 高频日志，便于测试功耗。 */

#if PAWR_UART_LOG_ENABLE
#define PAWR_LOG(...)                MenuModule_printf(__VA_ARGS__)
#else
#define PAWR_LOG(...)                do { } while(0)
#endif

void Broadcaster_AdvEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData);
static void Broadcaster_PAwRPeriodicEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData);
static bStatus_t Broadcaster_configurePAwR(uint8 advHandle);
static bStatus_t Broadcaster_setSubeventData(uint8 advHandle, uint8 subeventStart, uint8 subeventCount);

BLEAppUtil_EventHandler_t broadcasterAdvHandler =
{
    .handlerType    = BLEAPPUTIL_GAP_ADV_TYPE,
    .pEventHandler  = Broadcaster_AdvEventHandler,
    .eventMask      = BLEAPPUTIL_ADV_START_AFTER_ENABLE |
                      BLEAPPUTIL_ADV_END_AFTER_DISABLE
};

static BLEAppUtil_EventHandler_t broadcasterPAwRPeriodicHandler =
{
    .handlerType    = BLEAPPUTIL_GAP_PERIODIC_TYPE,
    .pEventHandler  = Broadcaster_PAwRPeriodicEventHandler,
    .eventMask      = BLEAPPUTIL_ADV_PERIODIC_ADV_SUBEVENT_DATA_REQ_EVENT |
                      BLEAPPUTIL_ADV_PERIODIC_ADV_RSP_HDR_REPORT_EVENT
};

uint8 broadcasterAdvHandle_1;

static uint8_t pawrAdvData[] =
{
    0x02, GAP_ADTYPE_FLAGS, GAP_ADTYPE_FLAGS_BREDR_NOT_SUPPORTED,
    0x10, GAP_ADTYPE_LOCAL_NAME_COMPLETE,
    'P', 'A', 'w', 'R', ' ', 'A', 'd', 'v', 'e', 'r', 't', 'i', 's', 'e', 'r'
};

static BLEAppUtil_AdvParams_t pawrAdvParams =
{
    .eventProps = 0,
    .primIntMin = PAWR_PERIODIC_INTERVAL,
    .primIntMax = PAWR_PERIODIC_INTERVAL,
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
    PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR subevent data: subevent %d status %d", subeventStart, status);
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
            PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR response report: subevent %d responses %d",
                     pRsp->subevent, pRsp->numResponses);
            if ((pRsp->responses != NULL) && (pRsp->numResponses > 0))
            {
                uint8_t *p = pRsp->responses;
                PAWR_LOG(APP_MENU_ADV_EVENT, 0, "PAwR response slot %d len %d first 0x%02x",
                         p[3], p[5], (p[5] > 0) ? p[6] : 0);
            }
            break;
        }

        default:
            break;
    }
}

bStatus_t Broadcaster_start()
{
    bStatus_t status = SUCCESS;

    status = BLEAppUtil_registerEventHandler(&broadcasterAdvHandler);
    if(status != SUCCESS)
    {
        return(status);
    }

    status = BLEAppUtil_registerEventHandler(&broadcasterPAwRPeriodicHandler);
    if(status != SUCCESS)
    {
        return(status);
    }

    status = BLEAppUtil_initAdvSet(&broadcasterAdvHandle_1, &broadcasterInitAdvSet1);
    if(status != SUCCESS)
    {
        return(status);
    }

    status = Broadcaster_configurePAwR(broadcasterAdvHandle_1);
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
