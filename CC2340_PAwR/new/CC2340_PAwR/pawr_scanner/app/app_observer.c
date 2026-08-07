/******************************************************************************

@file  app_observer.c

@brief PAwR scanner/responder validation application based on basic_ble observer.

******************************************************************************/

#if defined( HOST_CONFIG ) && ( HOST_CONFIG & ( OBSERVER_CFG ) )

#include <string.h>
#include "ti_ble_config.h"
#include "ti/ble/app_util/framework/bleapputil_api.h"
#include "ti/ble/app_util/menu/menu_module.h"
#include "ti/ble/host/gap/gap.h"
#include "ti/ble/host/gap/gap_scanner.h"
#include <app_main.h>
#include <FreeRTOS.h>
#include <task.h>

#define PAWR_ADV_SID       1
#define PAWR_TARGET_NAME   "PAwR Advertiser"
#define PAWR_SYNC_TIMEOUT  1000
#define PAWR_RSP_SLOT      0

void Observer_ScanEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData);
void Observer_addScanRes(GapScan_Evt_AdvRpt_t *pScanRpt);
static void Observer_PAwRPeriodicEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData);
static uint8_t Observer_matchName(uint8_t *pData, uint16_t dataLen);
static bStatus_t Observer_createPAwRSync(BLEAppUtil_GapScan_Evt_AdvRpt_t *pAdvRpt);
static bStatus_t Observer_setSubeventList(uint16_t syncHandle);
static bStatus_t Observer_sendResponse(GapScan_Evt_PeriodicAdvRptV2_t *pRpt);

BLEAppUtil_EventHandler_t observerScanHandler =
{
    .handlerType    = BLEAPPUTIL_GAP_SCAN_TYPE,
    .pEventHandler  = Observer_ScanEventHandler,
    .eventMask      = BLEAPPUTIL_SCAN_ENABLED |
                      BLEAPPUTIL_SCAN_DISABLED |
                      BLEAPPUTIL_ADV_REPORT
};

static BLEAppUtil_EventHandler_t observerPAwRPeriodicHandler =
{
    .handlerType    = BLEAPPUTIL_GAP_PERIODIC_TYPE,
    .pEventHandler  = Observer_PAwRPeriodicEventHandler,
    .eventMask      = BLEAPPUTIL_SCAN_PERIODIC_ADV_SYNC_EST_EVENT_V2 |
                      BLEAPPUTIL_SCAN_PERIODIC_ADV_REPORT_EVENT_V2 |
                      BLEAPPUTIL_SCAN_PERIODIC_ADV_SYNC_LOST_EVENT
};

const BLEAppUtil_ScanInit_t observerScanInitParams =
{
    .primPhy         = DEFAULT_SCAN_PHY,
    .scanType        = SCAN_TYPE_PASSIVE,
    .scanInterval    = DEFAULT_SCAN_INTERVAL,
    .scanWindow      = DEFAULT_SCAN_WINDOW,
    .advReportFields = SCAN_ADVRPT_FLD_ADDRTYPE | SCAN_ADVRPT_FLD_ADDRESS |
                       SCAN_ADVRPT_FLD_ADVSID | SCAN_ADVRPT_FLD_RSSI |
                       SCAN_ADVRPT_FLD_PRDADVINTERVAL | SCAN_ADVRPT_FLD_DATALEN,
    .scanPhys        = DEFAULT_SCAN_PHY,
    .fltPolicy       = SCANNER_FILTER_POLICY,
    .fltPduType      = SCAN_FLT_PDU_COMPLETE_ONLY,
    .fltMinRssi      = SCANNER_FILTER_MIN_RSSI,
    .fltDiscMode     = SCANNER_FILTER_DISC_MODE,
    .fltDup          = SCAN_FLT_DUP_DISABLE
};

const BLEAppUtil_ScanStart_t observerScanStartParams =
{
    .scanPeriod   = 0,
    .scanDuration = 0,
    .maxNumReport = 0
};

static App_scanResults observerScanRes[APP_MAX_NUM_OF_ADV_REPORTS] = {0};
static uint8 observerScanIndex = 0;
static uint8_t pawrSyncInProgress = FALSE;
static uint8_t pawrSynced = FALSE;

/* 周期广播接收统计：只统计 AUX_SYNC_IND 业务数据，不统计扩展广播同步入口。
 * 每个周期广播事件在 1 个数据信道上发 1 包，1 事件 = 1 次接收。 */
static uint32_t pawrRxCount = 0;        /* 实际收到的周期广播包数。 */
static uint32_t pawrGapLostCount = 0;   /* 事件计数器跳变导致的丢包数。 */
static uint32_t pawrSyncLostCount = 0;  /* 同步丢失次数。 */
static uint16_t pawrLastEventCounter = 0;
static uint8_t pawrCounterValid = FALSE; /* 事件计数基线是否有效。 */
static uint32_t pawrRxStartTick = 0;

static uint8_t Observer_matchName(uint8_t *pData, uint16_t dataLen)
{
    uint16_t idx = 0;
    const char target[] = PAWR_TARGET_NAME;
    uint8_t targetLen = sizeof(target) - 1;

    while ((pData != NULL) && (idx < dataLen))
    {
        uint8_t adLen = pData[idx];
        if ((adLen == 0) || ((idx + adLen) >= dataLen))
        {
            break;
        }

        if ((pData[idx + 1] == GAP_ADTYPE_LOCAL_NAME_COMPLETE) ||
            (pData[idx + 1] == GAP_ADTYPE_LOCAL_NAME_SHORT))
        {
            if (((adLen - 1) == targetLen) &&
                (memcmp(&pData[idx + 2], target, targetLen) == 0))
            {
                return TRUE;
            }
        }
        idx += adLen + 1;
    }

    return FALSE;
}

static bStatus_t Observer_createPAwRSync(BLEAppUtil_GapScan_Evt_AdvRpt_t *pAdvRpt)
{
    GapScan_PeriodicAdvCreateSyncParams_t syncParams =
    {
        .options = SCAN_PERIODIC_DO_NOT_USE_PERIODIC_ADV_LIST,
        .advAddrType = pAdvRpt->addrType,
        .skip = 0,
        .syncTimeout = PAWR_SYNC_TIMEOUT,
        .syncCteType = 0
    };

    memcpy(syncParams.advAddress, pAdvRpt->addr, B_ADDR_LEN);
    bStatus_t status = GapScan_PeriodicAdvCreateSync(PAWR_ADV_SID, &syncParams);
    MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR create sync status: %d", status);
    return status;
}

static bStatus_t Observer_setSubeventList(uint16_t syncHandle)
{
    static uint8_t subevents[] = { 0 };
    GapScan_PeriodicSyncSubeventParams_t params =
    {
        .syncHandle = syncHandle,
        .perAdvProps = 0,
        .numSubevents = sizeof(subevents),
        .subEvents = subevents
    };

    bStatus_t status = GapScan_SetPeriodicSyncSubevent(&params);
    MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR set subevent list status: %d", status);
    return status;
}

static bStatus_t Observer_sendResponse(GapScan_Evt_PeriodicAdvRptV2_t *pRpt)
{
    static uint8_t responseData[] = { 'R', 'S', 'P', 0 };
    responseData[3]++;

    GapScan_SetPeriodicResponseDataParams_t params =
    {
        .syncHandle = pRpt->syncHandle,
        .rqtEvent = pRpt->periodicEventCounter,
        .rqtSubevent = pRpt->subEvent,
        .rspSubevent = pRpt->subEvent,
        .rspSlot = PAWR_RSP_SLOT,
        .rspDataLen = sizeof(responseData),
        .pData = responseData
    };

    bStatus_t status = GapScan_SetPeriodicAdvResponseData(&params);
    if ((pawrRxCount % 25) == 0)
    {
        MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR response data status: %d", status);
    }
    return status;
}

void Observer_ScanEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData)
{
    BLEAppUtil_ScanEventData_t *scanMsg = (BLEAppUtil_ScanEventData_t *)pMsgData;

    switch (event)
    {
        case BLEAPPUTIL_ADV_REPORT:
        {
            BLEAppUtil_GapScan_Evt_AdvRpt_t *pAdvRpt = &scanMsg->pBuf->pAdvReport;
            if ((pawrSyncInProgress == FALSE) && (pawrSynced == FALSE) &&
                (pAdvRpt->advSid == PAWR_ADV_SID) && Observer_matchName(pAdvRpt->pData, pAdvRpt->dataLen))
            {
                MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR advertiser found, creating sync");
                if (Observer_createPAwRSync(pAdvRpt) == SUCCESS)
                {
                    pawrSyncInProgress = TRUE;
                }
            }
            break;
        }

        case BLEAPPUTIL_SCAN_ENABLED:
        {
            MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR scan started");
            break;
        }

        case BLEAPPUTIL_SCAN_DISABLED:
        {
            MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR scan disabled");
            break;
        }

        default:
            break;
    }
}

static void Observer_PAwRPeriodicEventHandler(uint32 event, BLEAppUtil_msgHdr_t *pMsgData)
{
    switch (event)
    {
        case BLEAPPUTIL_SCAN_PERIODIC_ADV_SYNC_EST_EVENT_V2:
        {
            GapScan_Evt_PeriodicAdvSyncEstV2_t *pEvt = (GapScan_Evt_PeriodicAdvSyncEstV2_t *)pMsgData;
            MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR sync established status %d handle %d subevents %d",
                              pEvt->status, pEvt->syncHandle, pEvt->numSubevents);
            if (pEvt->status == SUCCESS)
            {
                pawrSyncInProgress = FALSE;
                pawrSynced = TRUE;
                BLEAppUtil_scanStop();
                Observer_setSubeventList(pEvt->syncHandle);
                /* 重新同步后重置事件计数基线；总耗时从首次同步开始累计。 */
                pawrCounterValid = FALSE;
                pawrLastEventCounter = 0;
                if (pawrRxStartTick == 0)
                {
                    pawrRxStartTick = xTaskGetTickCount();
                }
            }
            else
            {
                pawrSyncInProgress = FALSE;
            }
            break;
        }

        case BLEAPPUTIL_SCAN_PERIODIC_ADV_REPORT_EVENT_V2:
        {
            GapScan_Evt_PeriodicAdvRptV2_t *pRpt = (GapScan_Evt_PeriodicAdvRptV2_t *)pMsgData;

            /* 事件计数器缺口检测：1 个周期广播事件 = 1 个计数器值，无 37/38/39 重复。 */
            uint16_t cur = pRpt->periodicEventCounter;
            if (pawrCounterValid)
            {
                uint16_t diff = (uint16_t)(cur - pawrLastEventCounter);
                if (diff > 1)
                {
                    pawrGapLostCount += (diff - 1);
                }
            }
            pawrLastEventCounter = cur;
            pawrCounterValid = TRUE;
            pawrRxCount++;

            uint32_t elapsedSec = (pawrRxStartTick == 0) ? 0 :
                                  ((xTaskGetTickCount() - pawrRxStartTick) * portTICK_PERIOD_MS / 1000);

            /* 每 60 次上报（约 60s）打印一次汇总；rate=recv/耗时秒（周期 1s 即成功率）。 */
            if ((pawrRxCount % 60) == 0)
            {
                uint32_t rate = (elapsedSec > 0) ? (pawrRxCount * 100 / elapsedSec) : 100;
                MenuModule_printf(APP_MENU_SCAN_EVENT, 0,
                                  "[PAwR RX] %lus recv=%lu rate=%lu%% gapLost=%lu syncLost=%lu",
                                  (unsigned long)elapsedSec, (unsigned long)pawrRxCount, (unsigned long)rate,
                                  (unsigned long)pawrGapLostCount, (unsigned long)pawrSyncLostCount);
            }

            /* 逐条日志降频到每 25 次，避免刷屏淹没汇总行。 */
            if ((pawrRxCount % 25) == 0)
            {
                MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR report: event %d subevent %d len %d",
                                  pRpt->periodicEventCounter, pRpt->subEvent, pRpt->dataLen);
            }

            if (pRpt->subEvent != 0xFF)
            {
                Observer_sendResponse(pRpt);
            }
            break;
        }

        case BLEAPPUTIL_SCAN_PERIODIC_ADV_SYNC_LOST_EVENT:
        {
            MenuModule_printf(APP_MENU_SCAN_EVENT, 0, "PAwR sync lost, restarting scan");
            pawrSyncLostCount++;
            pawrCounterValid = FALSE;
            pawrLastEventCounter = 0;
            pawrSyncInProgress = FALSE;
            pawrSynced = FALSE;
            BLEAppUtil_scanStart(&observerScanStartParams);
            break;
        }

        default:
            break;
    }
}

void Observer_addScanRes(GapScan_Evt_AdvRpt_t *pScanRpt)
{
    if(observerScanIndex < APP_MAX_NUM_OF_ADV_REPORTS)
    {
        observerScanRes[observerScanIndex].addressType = pScanRpt->addrType;
        memcpy(observerScanRes[observerScanIndex].address, pScanRpt->addr, B_ADDR_LEN);
        observerScanIndex++;
    }
}

uint8 Scan_getScanResList(App_scanResults **scanRes)
{
    *scanRes = observerScanRes;
    return observerScanIndex;
}

bStatus_t Observer_start()
{
    bStatus_t status = SUCCESS;

    status = BLEAppUtil_registerEventHandler(&observerScanHandler);
    if(status != SUCCESS)
    {
        return(status);
    }

    status = BLEAppUtil_registerEventHandler(&observerPAwRPeriodicHandler);
    if(status != SUCCESS)
    {
        return(status);
    }

    status = BLEAppUtil_scanInit(&observerScanInitParams);
    if(status != SUCCESS)
    {
        return(status);
    }

    status = BLEAppUtil_scanStart(&observerScanStartParams);
    if(status != SUCCESS)
    {
        return(status);
    }

    return(status);
}

#endif // ( HOST_CONFIG & ( OBSERVER_CFG ) )
