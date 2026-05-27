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



#define RX_RING_SIZE   1024
static uint8_t rx_ring[RX_RING_SIZE];
static uint16_t rx_ring_head = 0;
static uint16_t rx_ring_tail = 0;

static uint8_t ttc_uart_hw_send(const uint8_t *pData, uint16_t len);

/*******************************************************************************
 * GLOBAL VARIABLES
 */
ttcUart_t ttcUart;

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

    if (ttcUart.baudrate == 256000U) {
        uart_init.div = 9;
        uart_init.ovsr = 12;
        uart_init.ovsr_adj = 0x5AD;
    } else {
        uart_init.div = 20;
        uart_init.ovsr = 12;
        uart_init.ovsr_adj = 0x292;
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
    if (ttcUart.intReleaseDeadline == 0U) {
        ttc_uart_drive_int(0U);
    }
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
        rx_ring_head = 0;
        rx_ring_tail = 0;
    }

    ttcUart.intReleaseDeadline = 0U;
    ttcUart.wakeDelayDeadline = 0U;
    ttc_uart_drive_int(0U);
}

/*******************************************************************************
 * @brief  从中断上下文快速打开 UART 接收，避免 WAKEUP 拉低后首包丢失
 * @return none
 ******************************************************************************/
void ttc_uart_fast_wakeup(void)
{
    /* 1. 检查 WAKEUP 引脚是否真的处于有效电平 */
    if (ttc_gpio_read(WAKEUP_PIN) != ttc_uart_get_wakeup_active_level()) {
        return;
    }

    /* 2. 避免重复初始化 */
    if (ttcUart.uartEnabled) {
        return;
    }

    ttcUart.wakeupCheckPending = 1U;
    ttcUart.uartEnabled = 1U;

    /* 3. 彻底重新配置 UART 硬件 */
    ttc_uart_hw_config();
    UART_ClearRxFifo(UART);

    /* 4. 重新配置 GPIO 中断，确保在各种模式切换后依然有效 */
    {
        NVIC_InitTypeDef nvic_init;
        nvic_init.NVIC_IRQChannel = GPIO0_IRQn;
        nvic_init.NVIC_IRQChannelCmd = ENABLE;
        nvic_init.NVIC_IRQChannelPriority = 5;
        NVIC_Init(&nvic_init);
        
        GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
        GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
        GPIO_ClearINTPendingBit(GPIO_GetPin(WAKEUP_PIN));
    }

    ttc_uart_rx_enable(1U);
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
    GPIO_InitTypeDef gpio_init;
    NVIC_InitTypeDef nvic_init;
    ttc_gpio_mode_t wakeupMode = ttc_uart_get_wakeup_active_level() ?
                                 GPIO_MODE_INPUT_PULLDOWN :
                                 GPIO_MODE_INPUT_PULLUP;

    ttc_gpio_init_pin(INT_PIN, GPIO_MODE_OUTPUT_PP);
    ttc_uart_drive_int(0U);
    ttc_gpio_init_pin(WAKEUP_PIN, wakeupMode);

    GPIO_StructInit(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(WAKEUP_PIN);
    gpio_init.GPIO_Mode = GPIO_Mode_IN;
    gpio_init.GPIO_ITCmd = ENABLE;
    gpio_init.GPIO_ITTrigger = GPIO_INT_BOTH_EDGE;
    gpio_init.GPIO_ITDebounce = GPIO_INT_DEBOUNCE_ENABLE;
    GPIO_Init(&gpio_init);
    nvic_init.NVIC_IRQChannel = GPIO0_IRQn;
    nvic_init.NVIC_IRQChannelPriority = 5;
    nvic_init.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic_init);
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
    GPIO_ClearINTPendingBit(GPIO_GetPin(WAKEUP_PIN));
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
    ttcUart.wakeupStateLast = ttc_gpio_read(WAKEUP_PIN);
    ttcUart.wakeupCheckPending = 0U;

    /* 根据上电时 WAKEUP 的实际电平决定 UART 初始状态。
     * 用 fast_wakeup 统一处理，避免瞬态读错导致 uartEnabled 永久设为 1。 */
    ttc_uart_fast_wakeup();

}

/*******************************************************************************
 * @brief  UART 去初始化
 * @return none
 ******************************************************************************/
void ttc_uart_deinit(void)
{
    ttc_uart_rx_enable(0U);
    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
    ttcTxQueue_reset(&ttcUart.txQueue);
    UART_DeInit(UART);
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
    uint8_t wakeupState;
    void *evt_queue;

    GPIO_INTConfig(GPIO_GetPin(WAKEUP_PIN), DISABLE);
    GPIO_MaskINTConfig(GPIO_GetPin(WAKEUP_PIN), ENABLE);
    wakeupState = ttc_gpio_read(WAKEUP_PIN);
    ttcUart.wakeupStateLast = wakeupState;
    ttcUart.dlpsAllowed = (wakeupState == ttc_uart_get_wakeup_active_level()) ? 0U : 1U;

    if (wakeupState == ttc_uart_get_wakeup_active_level()) {
        ttc_uart_fast_wakeup();
    } else {
        ttc_uart_sleep_handler();
    }

    /* 发送消息通知任务，处理 WAKEUP 状态变化 */
    uint8_t event = EVENT_IO_TO_APP;
    evt_queue = ttc_ble_get_evt_queue();
    if (evt_queue != NULL) {
        os_msg_send(evt_queue, &event, 0);
    }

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
    void *evt_queue;

    /* 如果 UART 当前未使能（休眠态），立即清除 FIFO 并返回，防止任何数据进入系统 */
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

        /* 发送消息通知任务处理 RX 数据 */
        evt_queue = ttc_ble_get_evt_queue();
        if (evt_queue != NULL) {
            uint8_t ev = EVENT_IO_TO_APP;
            os_msg_send(evt_queue, &ev, 0);
        }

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
    uint16_t temp_head;
    uint16_t temp_tail;
    bool trigger = false;
    uint64_t now = os_sys_time_get();
    static uint64_t last_rx_tick = 0;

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
    if (temp_head == temp_tail || !ttcUart.uartEnabled) {
        last_rx_tick = 0;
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

        for (i = 0; i < data_len; i++) {
            uint8_t val = rx_ring[check_ptr];
            if (val == '\r' || val == '\n') {
                trigger = true;
                break;
            }
            check_ptr = (uint16_t)((check_ptr + 1U) % RX_RING_SIZE);
        }
    }

    if (trigger || data_len > (RX_RING_SIZE / 2U) || (now - last_rx_tick) > 50U) {
        static uint8_t temp_buf[512];
        uint16_t idx = 0;

        while (rx_ring_tail != temp_head && idx < sizeof(temp_buf)) {
            temp_buf[idx++] = rx_ring[rx_ring_tail];
            rx_ring_tail = (uint16_t)((rx_ring_tail + 1U) % RX_RING_SIZE);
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
