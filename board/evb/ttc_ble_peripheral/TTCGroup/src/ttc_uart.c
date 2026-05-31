/*******************************************************************************
 * @file ttc_uart.c
 *
 * @brief TTC UART driver for RTL8762.
 *
 * - Adds WAKEUP input gating aligned with the current CC2340 behavior.
 * - Adds INT output signaling for pending UART TX data.
 * - Keeps RX processing in the task loop to avoid heavy ISR work.
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include <stddef.h>
#include <string.h>
#include "rtl876x_gpio.h"
#include "rtl876x_nvic.h"
#include "rtl876x_rcc.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_uart.h"
#include "platform_utils.h"
#include "ftl.h"
#include "board.h"
#include "os_msg.h"
#include "os_sched.h"
#include "trace.h"
#include "ttc_ble.h"
#include "ttc_config.h"
#include "ttc_gpio.h"
#include "ttc_uart.h"
#include "ttc_util.h"

/*******************************************************************************
 * LOCAL VARIABLES
 */
static ttc_uart_rx_callback_t rx_callback = NULL;
static uint8_t ttc_uart_init_done = 0U;

static uint8_t ttc_uart_hw_send(const uint8_t *pData, uint16_t len);

#define RX_RING_SIZE   1024
static uint8_t rx_ring[RX_RING_SIZE];
static uint16_t rx_ring_head = 0;
static uint16_t rx_ring_tail = 0;

/*******************************************************************************
 * GLOBAL VARIABLES
 */
ttcUart_t ttcUart;

/*******************************************************************************
 * LOCAL CONSTANTS
 ******************************************************************************/
typedef struct {
    uint32_t baudrate;
    uint16_t div;
    uint16_t ovsr;
    uint16_t ovsr_adj;
} ttc_uart_baud_table_t;

#define UART_BAUD_TABLE_ENTRIES 10

static const ttc_uart_baud_table_t ttc_uart_baud_table[UART_BAUD_TABLE_ENTRIES] = {
    {   2400, 1295,  7, 0x7F7 },
    {   4800,  542, 10, 0x24A },
    {   9600,  271, 10, 0x24A },
    {  19200,  165,  7, 0x5AD },
    {  38400,   85,  7, 0x222 },
    {  57600,   55,  7, 0x5AD },
    { 115200,   20, 12, 0x252 },
    { 230400,   10, 12, 0x252 },
    { 256000,    9, 12, 0x5AD },
    { 921600,    3,  9, 0x2AA },
};

static bool ttc_uart_lookup_baudrate(uint32_t baudrate, uint16_t *pDiv,
                                     uint16_t *pOvsr, uint16_t *pOvsrAdj)
{
    uint8_t i;
    for (i = 0; i < UART_BAUD_TABLE_ENTRIES; i++) {
        if (ttc_uart_baud_table[i].baudrate == baudrate) {
            *pDiv = ttc_uart_baud_table[i].div;
            *pOvsr = ttc_uart_baud_table[i].ovsr;
            *pOvsrAdj = ttc_uart_baud_table[i].ovsr_adj;
            return true;
        }
    }
    return false;
}

/*******************************************************************************
 * @brief  配置 UART 硬件寄存器和 NVIC 中断
 * @return none
 ******************************************************************************/
static void ttc_uart_hw_config(void)
{
    UART_InitTypeDef uart_init;
    NVIC_InitTypeDef nvic_init;

    UART_StructInit(&uart_init);
    uart_init.rxTriggerLevel = UART_RX_FIFO_TRIGGER_LEVEL_1BYTE;

    if (!ttc_uart_lookup_baudrate(ttcUart.baudrate, &uart_init.div,
                                  &uart_init.ovsr, &uart_init.ovsr_adj)) {
        uart_init.div = 20;
        uart_init.ovsr = 12;
        uart_init.ovsr_adj = 0x252;
    }

    UART_Init(UART, &uart_init);

    nvic_init.NVIC_IRQChannel = UART0_IRQn;
    nvic_init.NVIC_IRQChannelCmd = ENABLE;
    nvic_init.NVIC_IRQChannelPriority = 5;
    NVIC_Init(&nvic_init);
}



/*******************************************************************************
 * LOCAL FUNCTIONS
 */
/*******************************************************************************
 * @brief  获取 WAKEUP 引脚有效电平
 * @return 0=低电平有效, 1=高电平有效
 ******************************************************************************/
uint8_t ttc_uart_get_wakeup_active_level(void)
{
    return ttcBle.wakeupPinEnableState ? 1U : 0U;
}

/*******************************************************************************
 * @brief  获取 INT 引脚有效电平
 * @return 0=低电平有效, 1=高电平有效
 ******************************************************************************/
static uint8_t ttc_uart_get_int_active_level(void)
{
    return ttcBle.intPinEnableState ? 1U : 0U;
}

/*******************************************************************************
 * @brief  驱动 INT 引脚输出
 * @param  active 1=输出有效电平, 0=输出无效电平
 * @return none
 ******************************************************************************/
static void ttc_uart_drive_int(uint8_t active)
{
    ttc_gpio_write(INT_PIN, active ? ttc_uart_get_int_active_level() :
                            (uint8_t)!ttc_uart_get_int_active_level());
}

static void ttc_uart_release_int(void)
{
    if (ttcBle.intPinRelease10ms) {
        ttcUart.intReleaseDeadline = 0U;
        platform_delay_ms(UART_INT_RELEASE_MS);
    } else {
        ttcUart.intReleaseDeadline = 0U;
    }

    if (ttcTxQueue_empty(&ttcUart.txQueue)) {
        ttc_uart_drive_int(0U);
    }
}

/*******************************************************************************
 * @brief  使能或关闭 UART RX 中断
 * @param  enable 1=使能, 0=关闭
 * @return none
 ******************************************************************************/
static void ttc_uart_rx_enable(uint8_t enable)
{
    UART_INTConfig(UART, UART_INT_RD_AVA | UART_INT_LINE_STS, enable ? ENABLE : DISABLE);
}

/*******************************************************************************
 * @brief  直接向 UART 硬件发送数据
 * @param  pData 数据指针
 * @param  len   数据长度
 * @return SUCCESS=发送成功, FAILURE=发送失败
 ******************************************************************************/
static uint8_t ttc_uart_hw_send(const uint8_t *pData, uint16_t len)
{
    uint16_t i;
    uint32_t timeout;

    if (pData == NULL || len == 0U) {
        return FAILURE;
    }

    for (i = 0; i < len; i++) {
        timeout = 2000U;
        while (UART_GetFlagState(UART, UART_FLAG_THR_EMPTY) != SET) {
            if (--timeout == 0U) {
                return FAILURE;
            }
        }

        UART_SendData(UART, (uint8_t *)&pData[i], 1);
    }

    return SUCCESS;
}

/*******************************************************************************
 * @brief  UART 发送队列写目标回调
 * @param  pData 数据指针
 * @param  len   数据长度
 * @return SUCCESS=发送成功, FAILURE=当前不可发送
 ******************************************************************************/
static uint8_t txQueueCbWriteToTarget(uint8_t *pData, uint16_t len)
{
    if (!ttcUart.uartEnabled || pData == NULL || len == 0U) {
        return FAILURE;
    }

    if (ttcUart.wakeDelayDeadline != 0U) {
        return FAILURE;
    }

    return ttc_uart_hw_send(pData, len);
}

/*******************************************************************************
 * @brief  UART 发送队列发送条件判断回调
 * @return TX_QUEUE_STA_ALLOW=允许发送, TX_QUEUE_STA_PAUSE=暂停发送
 ******************************************************************************/
static ttcTxQueueState_t txQueueCbJudgeSentCondition(void)
{
    if (!ttcUart.uartEnabled) {
        ttc_uart_drive_int(1U);
        return TX_QUEUE_STA_PAUSE;
    }

    if (ttcUart.wakeDelayDeadline != 0U) {
        return TX_QUEUE_STA_PAUSE;
    }

    return TX_QUEUE_STA_ALLOW;
}

/*******************************************************************************
 * @brief  UART 发送队列全部发送完成回调
 * @return none
 ******************************************************************************/
static void txQueueCbAllSendComplete(void)
{
    ttc_uart_release_int();
}

/*******************************************************************************
 * @brief  处理 WAKEUP 无效后的 UART 休眠态切换
 * @return none
 ******************************************************************************/
static void ttc_uart_sleep_handler(void)
{
    if (ttcUart.uartEnabled) {
        ttcUart.uartEnabled = 0U;
        ttc_uart_rx_enable(0U);
        /* 清除硬件 FIFO 和软件 Ring Buffer，确保唤醒后不会处理休眠期间残留的无效数据 */
        UART_ClearRxFifo(UART);
        UART_DeInit(UART);
        rx_ring_head = 0;
        rx_ring_tail = 0;
    }

    ttcUart.intReleaseDeadline = 0U;
    ttcUart.wakeDelayDeadline = 0U;
    ttcUart.wakeupCheckPending = 0U;
    ttc_uart_drive_int(0U);
}

static void ttc_uart_sync_wakeup_state(uint8_t wakeupState)
{
    ttcUart.wakeupStateLast = wakeupState;
    ttcUart.dlpsAllowed = (wakeupState == ttc_uart_get_wakeup_active_level()) ? 0U : 1U;
    ttcUart.wakeupCheckPending = 0U;

    if (wakeupState == ttc_uart_get_wakeup_active_level()) {
        ttc_uart_fast_wakeup();
    } else {
        ttc_uart_sleep_handler();
    }
}

static void ttc_uart_restore_wakeup_gpio(void)
{
    GPIO_InitTypeDef gpio_init;
    NVIC_InitTypeDef nvic_init;
    ttc_gpio_mode_t wakeupMode = ttc_uart_get_wakeup_active_level() ?
                                 GPIO_MODE_INPUT_PULLDOWN :
                                 GPIO_MODE_INPUT_PULLUP;

    ttc_gpio_init_pin(WAKEUP_PIN, wakeupMode);

    GPIO_StructInit(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(WAKEUP_PIN);
    gpio_init.GPIO_Mode = GPIO_Mode_IN;
    gpio_init.GPIO_ITCmd = ENABLE;
    gpio_init.GPIO_ITTrigger = GPIO_INT_BOTH_EDGE;
    gpio_init.GPIO_ITDebounce = GPIO_INT_DEBOUNCE_ENABLE;
    GPIO_Init(&gpio_init);

    nvic_init.NVIC_IRQChannel = GPIO0_IRQn;
    nvic_init.NVIC_IRQChannelCmd = ENABLE;
    nvic_init.NVIC_IRQChannelPriority = 5;
    NVIC_Init(&nvic_init);

    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
    GPIO_ClearINTPendingBit(GPIO_GetPin(WAKEUP_PIN));
}

void ttc_uart_schedule_wakeup_check(void)
{
    ttcUart.wakeupCheckPending = 1U;
}

static void ttc_uart_restore_active_pins(void)
{
    /* WAKEUP 已有效时，强制恢复 UART pinmux，避免 TX 残留在 IDLE_MODE。 */
    Pinmux_Config(DATA_UART_TX_PIN, UART0_TX);
    Pinmux_Config(DATA_UART_RX_PIN, UART0_RX);
    Pad_Config(DATA_UART_TX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_HIGH);
    Pad_Config(DATA_UART_RX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);
}

/*******************************************************************************
 * @brief  从中断上下文快速打开 UART 接收，避免 WAKEUP 拉低后首包丢失
 * @return none
 ******************************************************************************/
void ttc_uart_fast_wakeup(void)
{
    /* 先把 WAKEUP pin 恢复成 GPIO 输入模式，避免 DLPS 退出后读到错误电平。 */
    ttc_uart_restore_wakeup_gpio();

    /* 1. 检查 WAKEUP 引脚是否真的处于有效电平 */
    if (ttc_gpio_read(WAKEUP_PIN) != ttc_uart_get_wakeup_active_level()) {
        return;
    }

    /* 2. 避免重复配置：只在新需要时才重新配硬件，已经配好的不重复操作 */
    bool need_hw_config = !ttcUart.uartEnabled;

    ttcUart.wakeupCheckPending = 1U;
    ttcUart.uartEnabled = 1U;

    if (need_hw_config) {
        ttc_uart_hw_config();
        UART_ClearRxFifo(UART);
    }

    ttc_uart_restore_active_pins();

    ttc_uart_rx_enable(1U);
}

void ttc_uart_handle_wakeup_state(uint8_t wakeupState)
{
    ttc_uart_sync_wakeup_state(wakeupState);
}

/*******************************************************************************
 * @brief  进入 DLPS 前关闭 UART 收发状态
 * @return none
 ******************************************************************************/
void ttc_uart_enter_dlps(void)
{
    ttc_uart_sleep_handler();
}

/*******************************************************************************
 * @brief  查询当前是否允许进入 DLPS
 * @return true=允许, false=禁止
 ******************************************************************************/
bool ttc_uart_dlps_allowed(void)
{
    return ttcUart.dlpsAllowed ? true : false;
}

/*******************************************************************************
 * @brief  设置当前是否允许进入 DLPS
 * @param  allowed true=允许, false=禁止
 * @return none
 ******************************************************************************/
void ttc_uart_set_dlps_allowed(bool allowed)
{
    ttcUart.dlpsAllowed = allowed ? 1U : 0U;
}

/*******************************************************************************
 * @brief  初始化 WAKEUP 和 INT 引脚
 * @return none
 ******************************************************************************/
static void ttc_uart_init_wakeup_and_int_pin(void)
{
    ttc_gpio_init_pin(INT_PIN, GPIO_MODE_OUTPUT_PP);
    ttc_uart_drive_int(0U);
    ttc_uart_restore_wakeup_gpio();

    if (ttc_gpio_read(WAKEUP_PIN) == ttc_uart_get_wakeup_active_level()) {
        ttc_uart_fast_wakeup();
    }
}

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  UART 初始化
 * @param  baudrate 波特率
 * @return none
 ******************************************************************************/
void ttc_uart_init(uint32_t baudrate)
{
    Pinmux_Config(DATA_UART_TX_PIN, UART0_TX);
    Pinmux_Config(DATA_UART_RX_PIN, UART0_RX);

    Pad_Config(DATA_UART_TX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_HIGH);
    Pad_Config(DATA_UART_RX_PIN, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);

    RCC_PeriphClockCmd(APBPeriph_UART0, APBPeriph_UART0_CLOCK, ENABLE);

    memset(&ttcUart, 0, sizeof(ttcUart));
    ttcUart.baudrate = baudrate;
    ttcUart.wordLen = UART_DEFAULT_DATALEN;
    ttcUart.stopBits = UART_DEFAULT_STOPBIT;
    ttcUart.parity = UART_DEFAULT_PARITY;

    ttc_uart_load_config();

    ttc_uart_init_wakeup_and_int_pin();

    ttc_uart_hw_config();

    /* 初始化 ring buffer 和 TX 队列 */
    rx_ring_head = 0;
    rx_ring_tail = 0;
    ttcTxQueue_init(&ttcUart.txQueue);
    ttcUart.txQueue.flag.failedResend = 1U;
    ttcUart.txQueue.flag.sendConfirm = 0U;
    ttcUart.txQueue.judgeSentConditionCb = txQueueCbJudgeSentCondition;
    ttcUart.txQueue.writeToTargetCb = txQueueCbWriteToTarget;
    ttcUart.txQueue.allSendCompleteCb = txQueueCbAllSendComplete;
    ttcUart.wakeupCheckPending = 0U;

    /* 初始化尾声再按当前 WAKEUP 电平做一次强制同步，避免上电即有效但无边沿时状态卡死。 */
    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
    platform_delay_ms(2U);
    ttc_uart_sync_wakeup_state(ttc_gpio_read(WAKEUP_PIN));
    GPIO_ClearINTPendingBit(GPIO_GetPin(WAKEUP_PIN));
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);

    ttc_uart_init_done = 1U;

}

/*******************************************************************************
 * @brief  UART 去初始化
 * @return none
 ******************************************************************************/
void ttc_uart_deinit(void)
{
    ttc_uart_init_done = 0U;
    ttc_uart_rx_enable(0U);
    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
    ttcTxQueue_reset(&ttcUart.txQueue);
    UART_DeInit(UART);
}

/*******************************************************************************
 * @brief  动态重配置 UART 参数 (波特率 + 数据位 + 停止位 + 校验)
 *         AT+UART_CFG 文档格式:
 *           baudrate: 1200~921600
 *           dataBits: 0=5bit, 1=6bit, 2=7bit, 3=8bit(RTL8762仅支持2和3)
 *           stopBits: 0=1bit, 1=2bit
 *   parity:   0=none, 1=even, 2=odd, 3=fixed0, 4=fixed1
 * @param  baudrate 新波特率
 * @param  dataBits 数据位 (文档格式 2=7bit, 3=8bit)
 * @param  stopBits 停止位 (文档格式 0=1bit, 1=2bit)
 * @param  parity   校验 (文档格式 0=none, 1=even, 2=odd)
 * @return true=配置成功, false=不支持的波特率或无效参数
 ******************************************************************************/
bool ttc_uart_reconfig(uint32_t baudrate, uint8_t dataBits, uint8_t stopBits, uint8_t parity)
{
    uint16_t div, ovsr, ovsr_adj;
    uint16_t hw_wordLen, hw_stopBits, hw_parity;

    if (!ttc_uart_lookup_baudrate(baudrate, &div, &ovsr, &ovsr_adj)) {
        return false;
    }

    if (dataBits != 2U && dataBits != 3U) {
        return false;
    }

    if (stopBits > 1U || parity > 4U) {
        return false;
    }

    hw_wordLen = (dataBits == 3U) ? UART_WROD_LENGTH_8BIT : UART_WROD_LENGTH_7BIT;
    hw_stopBits = (stopBits != 0U) ? UART_STOP_BITS_2 : UART_STOP_BITS_1;

    switch (parity) {
    case 1:
        hw_parity = UART_PARITY_EVEN;
        break;
    case 2:
        hw_parity = UART_PARITY_ODD;
        break;
    default:
        hw_parity = UART_PARITY_NO_PARTY;
        break;
    }

    ttc_uart_rx_enable(0U);

    ttcUart.baudrate = baudrate;
    ttcUart.wordLen = dataBits;
    ttcUart.stopBits = stopBits;
    ttcUart.parity = parity;
    UART_ChangeBaudRate(UART, div, ovsr, ovsr_adj);
    UART_ChangeParams(UART, hw_parity, hw_stopBits, hw_wordLen);

    ttc_uart_rx_enable(1U);

    return true;
}

void ttc_uart_save_config(void)
{
    ttcUartCfgFlash_t cfg;

    cfg.sign     = TTC_UART_CFG_SIGN;
    cfg.baudrate = ttcUart.baudrate;
    cfg.dataBits = ttcUart.wordLen;
    cfg.stopBits = ttcUart.stopBits;
    cfg.parity   = ttcUart.parity;

    ftl_save(&cfg, TTC_FTL_OFFSET_UART_CFG, sizeof(cfg));
}

bool ttc_uart_load_config(void)
{
    ttcUartCfgFlash_t cfg;

    memset(&cfg, 0, sizeof(cfg));
    if (ftl_load(&cfg, TTC_FTL_OFFSET_UART_CFG, sizeof(cfg)) != 0) {
        return false;
    }

    if (cfg.sign != TTC_UART_CFG_SIGN) {
        return false;
    }

    if (cfg.baudrate == 0 ||
        (cfg.dataBits != 2 && cfg.dataBits != 3) ||
        cfg.stopBits > 1 || cfg.parity > 4) {
        return false;
    }

    ttcUart.baudrate = cfg.baudrate;
    ttcUart.wordLen  = cfg.dataBits;
    ttcUart.stopBits = cfg.stopBits;
    ttcUart.parity   = cfg.parity;

    return true;
}

/*******************************************************************************
 * @brief  发送数据到 UART 发送队列
 * @param  pData 数据指针
 * @param  len   数据长度
 * @return none
 ******************************************************************************/
void ttc_uart_send(uint8_t *pData, uint16_t len)
{
    if (pData == NULL || len == 0U) {
        return;
    }

    ttcUart.intReleaseDeadline = 0U;
    ttc_uart_drive_int(1U);
    ttcTxQueue_writeData(&ttcUart.txQueue, pData, len);
}

/*******************************************************************************
 * @brief  发送单字节到 UART
 * @param  data 单字节数据
 * @return none
 ******************************************************************************/
void ttc_uart_send_byte(uint8_t data)
{
    ttc_uart_send(&data, 1);
}

/*******************************************************************************
 * @brief  注册 UART RX 回调
 * @param  cb 回调函数
 * @return none
 ******************************************************************************/
void ttc_uart_set_rx_callback(ttc_uart_rx_callback_t cb)
{
    rx_callback = cb;
}

/*******************************************************************************
 * @brief  查询 UART 是否仍有待发送数据
 * @return true=正在发送或队列非空, false=空闲
 ******************************************************************************/
bool ttc_uart_is_sending(void)
{
    return !ttcTxQueue_empty(&ttcUart.txQueue) ||
           (UART_GetFlagState(UART, UART_FLAG_THR_EMPTY) != SET);
}

/*******************************************************************************
 * @brief  查询 UART 是否允许进入低功耗休眠
 * @return true=可以休眠, false=繁忙
 ******************************************************************************/
bool ttc_uart_can_sleep(void)
{
    if (!ttc_uart_init_done) {
        return false;
    }

    /* 1. 硬件正在发送时不能睡眠 */
    if (UART_GetFlagState(UART, UART_FLAG_THR_EMPTY) != SET) {
        return false;
    }

    /* 2. 软件 ring buffer 中仍有待处理数据时不能睡眠 */
    if (rx_ring_head != rx_ring_tail) {
        return false;
    }

    /* 3. 如果 Host 是活跃的且我们有队列数据要发，不能睡眠 */
    if (ttcUart.uartEnabled && !ttcTxQueue_empty(&ttcUart.txQueue)) {
        return false;
    }

    /* 
     * 注意: 如果有待发数据但 Host 不活跃 (uartEnabled=0)，我们允许进入 DLPS。
     * 因为我们已经拉了 INT 通知 Host，Host 唤醒我们后会触发 WAKEUP 中断将我们唤醒。
     */
    return true;
}

#if (WAKEUP_PIN != P0_0)
#error "Current WAKEUP pin handler expects WAKEUP_PIN to map to GPIO0."
#endif
/*******************************************************************************
 * @brief  WAKEUP 引脚中断处理函数
 * @return none
 ******************************************************************************/
void GPIO0_Handler(void)
{
    uint8_t activeLevel;
    uint8_t wakeupState;

    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
    wakeupState = ttc_gpio_read(WAKEUP_PIN);
    activeLevel = ttc_uart_get_wakeup_active_level();
    ttc_uart_sync_wakeup_state(wakeupState);

    /* 任务上下文再收敛一次 UART 状态，确保 DLPS/普通 GPIO 路径行为一致。 */
    ttc_ble_post_io_message(IO_MSG_TYPE_OTHERS,
                            (wakeupState == activeLevel) ? TTC_IO_MSG_SUBTYPE_UART_WAKEUP :
                                                           TTC_IO_MSG_SUBTYPE_UART_SLEEP,
                            wakeupState);

    GPIO_ClearINTPendingBit(GPIO_GetPin(WAKEUP_PIN));
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
}

/*******************************************************************************
 * @brief  UART0 中断处理函数
 * @return none
 ******************************************************************************/
void UART0_Handler(void)
{
    uint32_t int_status = UART_GetIID(UART);
    uint8_t ch;

    /* 如果 WAKEUP 已经有效但 UART 状态还没跟上，先补做一次快速恢复。 */
    if (!ttcUart.uartEnabled &&
        ttc_gpio_read(WAKEUP_PIN) == ttc_uart_get_wakeup_active_level()) {
        ttc_uart_fast_wakeup();
    }

    /* 如果 UART 当前仍未使能（休眠态），立即清除 FIFO 并返回，防止无效数据进入系统 */
    if (!ttcUart.uartEnabled) {
        UART_ClearRxFifo(UART);
        return;
    }

    if (int_status == UART_INT_ID_RX_LEVEL_REACH ||
        int_status == UART_INT_ID_RX_TMEOUT) {
        while (UART_GetFlagState(UART, UART_FLAG_RX_DATA_RDY) == SET) {
            uint16_t next_head;

            UART_ReceiveData(UART, &ch, 1);
            next_head = (uint16_t)((rx_ring_head + 1U) % RX_RING_SIZE);
            if (next_head != rx_ring_tail) {
                rx_ring[rx_ring_head] = ch;
                rx_ring_head = next_head;
            }
        }

        /* 投递明确的 UART_RX_DATA 消息，把主任务从阻塞等待中唤醒去跑 parser。 */
        ttc_ble_post_io_message(IO_MSG_TYPE_OTHERS, TTC_IO_MSG_SUBTYPE_UART_RX_DATA, 0U);

        if (ttcUart.uartEnabled) {
            ttc_uart_rx_enable(1U);
        }
    } else if (int_status == UART_INT_ID_LINE_STATUS) {
        /* 读取 LSR 以清除中断，并清理 RX FIFO 防止卡死 */
        uint32_t lsr = UART->LSR;
        UART_ClearRxFifo(UART);
    }
}

/*******************************************************************************
 * @brief  UART 任务处理函数
 * @return none
 ******************************************************************************/
void ttc_uart_process(void)
{
    uint16_t data_len;
    uint16_t deliver_len = 0;
    uint16_t temp_head;
    uint16_t temp_tail;
    bool trigger = false;
    uint64_t now = os_sys_time_get();
    static uint64_t last_rx_tick = 0;
    uint8_t wakeupState;
    uint8_t activeLevel;

    if (ttcUart.wakeupCheckPending) {
        ttc_uart_restore_wakeup_gpio();
    }

    wakeupState = ttc_gpio_read(WAKEUP_PIN);
    activeLevel = ttc_uart_get_wakeup_active_level();
    ttcUart.wakeupStateLast = wakeupState;
    ttcUart.dlpsAllowed = (wakeupState == activeLevel) ? 0U : 1U;
    ttcUart.wakeupCheckPending = 0U;
    if (wakeupState == activeLevel) {
        if (!ttcUart.uartEnabled) {
            ttc_uart_fast_wakeup();
        }
    } else {
        if (ttcUart.uartEnabled) {
            ttc_uart_sleep_handler();
        }
    }

    if (ttcUart.wakeDelayDeadline != 0U && now >= ttcUart.wakeDelayDeadline) {
        ttcUart.wakeDelayDeadline = 0U;
    } else if (ttcUart.uartEnabled) {
        ttcTxQueue_check(&ttcUart.txQueue);
    }

    if (ttcUart.intReleaseDeadline != 0U && now >= ttcUart.intReleaseDeadline) {
        ttcUart.intReleaseDeadline = 0U;
        if (ttcTxQueue_empty(&ttcUart.txQueue)) {
            ttc_uart_drive_int(0U);
        }
    }

    temp_head = rx_ring_head;
    temp_tail = rx_ring_tail;
    if (temp_head == temp_tail) {
        last_rx_tick = 0;
        return;
    }

    if (!ttcUart.uartEnabled) {
        return;
    }

    if (last_rx_tick == 0U) {
        last_rx_tick = now;
    }

    if (temp_head >= temp_tail) {
        data_len = (uint16_t)(temp_head - temp_tail);
    } else {
        data_len = (uint16_t)(RX_RING_SIZE - temp_tail + temp_head);
    }

    {
        uint16_t check_ptr = temp_tail;
        uint16_t i;
        uint8_t prev = 0U;
        uint8_t last_val = 0U;

        for (i = 0; i < data_len; i++) {
            uint8_t val = rx_ring[check_ptr];
            last_val = val;
            if (prev == '\r' && val == '\n') {
                trigger = true;
                deliver_len = (uint16_t)(i + 1U);
                break;
            }
            prev = val;
            check_ptr = (uint16_t)((check_ptr + 1U) % RX_RING_SIZE);
        }

        if (!trigger) {
            if (data_len > (RX_RING_SIZE / 2U)) {
                trigger = true;
                deliver_len = data_len;
            } else if ((now - last_rx_tick) > 50U) {
                /* 如果最后一个字节是 '\r'，继续等待 '\n'，避免把 CRLF 拆成两包。 */
                if (last_val != '\r') {
                    trigger = true;
                    deliver_len = data_len;
                }
            }
        }
    }

    if (trigger && deliver_len > 0U) {
        static uint8_t temp_buf[512];
        uint16_t idx = 0;
        uint16_t remaining = deliver_len;

        while (remaining > 0U && idx < sizeof(temp_buf)) {
            temp_buf[idx++] = rx_ring[rx_ring_tail];
            rx_ring_tail = (uint16_t)((rx_ring_tail + 1U) % RX_RING_SIZE);
            remaining--;
        }

        last_rx_tick = 0;
        if (idx > 0U && rx_callback != NULL) {
            rx_callback(temp_buf, idx);
        }

        /* RX 回调可能会排入新的 UART TX 数据，这里立即再推进一次发送。 */
        if (ttcUart.uartEnabled && ttcUart.wakeDelayDeadline == 0U) {
            ttcTxQueue_check(&ttcUart.txQueue);
        }
    }
}
