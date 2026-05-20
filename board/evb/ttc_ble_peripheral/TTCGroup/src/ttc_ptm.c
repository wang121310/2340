/*******************************************************************************
 * @file ttc_ptm.c
 *
 * @brief TTC 产测 (PTM) 模块实现 — RTL8762 实现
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
#include "rtl876x_gpio.h"
#include "rtl876x_pinmux.h"
#include "rtl876x_uart.h"
#include "rtl876x_rcc.h"
#include "rtl876x_nvic.h"
#include "rtl876x_wdg.h"
#include "platform_utils.h"
#include "os_sched.h"
#include "gap_dtm.h"
#include "gap_le.h"
#include "gap_msg.h"
#include "ttc_config.h"
#include "ttc_ptm.h"
#include "ttc_uart.h"
#include "ttc_cmd.h"

/*******************************************************************************
* GLOBAL VARIABLES
*/
extern uint32_t ptm_reset_code;

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief PTM 模式标志 */
static bool ptm_mode_flag = false;

/** @brief AT+PTMTEST 连续正确计数 */
static uint8_t ptm_test_num = 0;

/** @brief DTM 测试完成标志 (由 GAP 回调设置) */
static volatile uint8_t dtm_test_done = 0;

/** @brief DTM 收发包数 */
static volatile uint16_t dtm_packet_count = 0;

/** @brief HCI 接收缓冲区 */
#define HCI_RX_BUF_SIZE   256
static uint8_t hci_rx_buf[HCI_RX_BUF_SIZE];
static uint16_t hci_rx_idx = 0;

/* 仅接受带明确软件复位原因的 PTM 进入请求，避免 noinit 标志残留导致误进 PTM。 */
#define TTC_PTM_RESET_REASON  SWITCH_TEST_MODE

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  GPIO 电平检测 — 判断是否通过 GPIO 进入产测模式
 * @return true=进入产测模式, false=正常模式
 ******************************************************************************/
bool ttc_ptm_gpio_check(void)
{
    uint8_t count = 0;

    /* 配置检测引脚 */
    Pinmux_Config(PTM_PIN_LOW1, DWGPIO);
    Pinmux_Config(PTM_PIN_LOW2, DWGPIO);
    Pinmux_Config(PTM_PIN_HIG1, DWGPIO);
    Pinmux_Config(PTM_PIN_HIG2, DWGPIO);

    /* LOW1/LOW2 上拉输入 — 接地为 LOW, 悬空为 HIGH */
    Pad_Config(PTM_PIN_LOW1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_LOW2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* HIG1/HIG2 下拉输入 — 接VDD为 HIGH, 悬空为 LOW */
    Pad_Config(PTM_PIN_HIG1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);

    /* 初始化 GPIO 为输入模式 */
    GPIO_InitTypeDef gpio_init;
    GPIO_StructInit(&gpio_init);
    gpio_init.GPIO_Mode = GPIO_Mode_IN;

    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_LOW1);
    GPIO_Init(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_LOW2);
    GPIO_Init(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_HIG1);
    GPIO_Init(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(PTM_PIN_HIG2);
    GPIO_Init(&gpio_init);

    /* 连续采样 100 次 (总延时约 10ms), 全部满足才确认 */
    while (count < 100) {
        if (GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_LOW1)) == 0 &&
            GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_LOW2)) == 0 &&
            GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_HIG1)) == 1 &&
            GPIO_ReadInputDataBit(GPIO_GetPin(PTM_PIN_HIG2)) == 1) {
            count++;
            platform_delay_us(100);
        } else {
            break;
        }
    }

    if (count >= 100) {
        return true;
    }

    /* 非 PTM 模式, 恢复引脚为默认状态 */
    Pad_Config(PTM_PIN_LOW1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_LOW2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG1, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
    Pad_Config(PTM_PIN_HIG2, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);

    return false;
}

/*******************************************************************************
 * @brief  设置 PTM 复位码
 * @return none
 ******************************************************************************/
void ttc_ptm_set_reset_code(void)
{
    ptm_reset_code = PTM_RESET_CODE_ENTER;
}

/*******************************************************************************
 * @brief  设置 PTM 模式标志
 * @param  flag 模式标志
 * @return none
 ******************************************************************************/
void ttc_ptm_set_mode(bool flag)
{
    ptm_mode_flag = flag;
}

/*******************************************************************************
 * @brief  获取 PTM 模式标志
 * @return true=产测模式, false=正常模式
 ******************************************************************************/
bool ttc_ptm_get_mode(void)
{
    return ptm_mode_flag;
}

/*******************************************************************************
 * @brief  检查上电时间是否在 3 秒内
 * @return true=在 3 秒内, false=不在
 ******************************************************************************/
static bool ttc_ptm_within_3_seconds(void)
{
    /* 使用系统 time 获取上电至今的毫秒数 */
    uint64_t current_ms = os_sys_time_get();

    if (current_ms <= 3000) {
        return true;
    }
    return false;
}

/*******************************************************************************
 * @brief  处理 AT+PTMTEST 指令
 * @param  param  序列号 (0/1/2)
 * @return none
 ******************************************************************************/
void ttc_ptm_handle_at_cmd(uint8_t param)
{
    if (!ttc_ptm_within_3_seconds()) {
        ptm_test_num = 0;
        return;
    }

    if (ptm_test_num == param) {
        ptm_test_num++;

        if (ptm_test_num >= 3) {
            ttc_ptm_set_reset_code();
            /* 复位进入 PTM */
            platform_delay_ms(500);
            WDG_SystemReset(RESET_ALL_EXCEPT_AON, TTC_PTM_RESET_REASON);
        }
    } else {
        /* 序列号不匹配, 重置计数 */
        ptm_test_num = 0;
    }
}

/*******************************************************************************
 * @brief  HCI 命令解析 — 从 UART 接收的 HCI 包中提取命令并分发
 * @param  data    接收到的字节
 * @param  len     字节数
 * @return none
 ******************************************************************************/
static void ttc_ptm_hci_process(uint8_t *data, uint16_t len)
{
    uint16_t i;

    for (i = 0; i < len; i++) {
        hci_rx_buf[hci_rx_idx++] = data[i];

        /* 至少有 HCI 包类型 + 最小命令头 = 1 + 2 + 1 = 4 字节 */
        if (hci_rx_idx < 4) {
            continue;
        }

        /* 只处理 HCI Command 包 */
        if (hci_rx_buf[0] != HCI_CMD_PACKET) {
            /* 包类型不对, 丢弃并重新同步 */
            hci_rx_idx = 0;
            continue;
        }

        uint16_t opcode = hci_rx_buf[1] | (hci_rx_buf[2] << 8);
        uint8_t  param_len = hci_rx_buf[3];

        /* 检查是否接收完整 */
        if (hci_rx_idx < (uint16_t)(4 + param_len)) {
            continue;   /* 数据不完整, 继续接收 */
        }

        /* 处理完整的 HCI 命令 */
        switch (opcode) {

        case HCI_LE_RECEIVER_TEST_OPCODE:
            /* HCI_LE_Receiver_Test: ParamLen=1, Channel */
            if (param_len >= 1) {
                le_dtm_receiver_test(hci_rx_buf[4]);
            }
            break;

        case HCI_LE_TRANSMITTER_TEST_OPCODE:
            /* HCI_LE_Transmitter_Test: ParamLen=3, Channel + DataLen + PktPl */
            if (param_len >= 3) {
                le_dtm_transmitter_test(hci_rx_buf[4], hci_rx_buf[5], hci_rx_buf[6]);
            }
            break;

        case HCI_LE_TEST_END_OPCODE:
            /* HCI_LE_Test_End: ParamLen=0 */
            le_dtm_test_end();
            break;

#if F_BT_LE_5_0_SUPPORT
        case HCI_LE_ENHANCED_RECEIVER_TEST:
            /* ParamLen=3, Channel + PHY + ModIdx */
            if (param_len >= 3) {
                le_dtm_enhanced_receiver_test(hci_rx_buf[4], hci_rx_buf[5], hci_rx_buf[6]);
            }
            break;

        case HCI_LE_ENHANCED_TRANSMITTER_TEST:
            /* ParamLen=4, Channel + DataLen + PktPl + PHY */
            if (param_len >= 4) {
                le_dtm_enhanced_transmitter_test(hci_rx_buf[4], hci_rx_buf[5], hci_rx_buf[6], hci_rx_buf[7]);
            }
            break;
#endif

        /* HCI_Reset */
        case 0x0C03:
            {
                uint8_t evt[] = { HCI_EVT_PACKET, HCI_EVT_CMD_COMPLETE, 0x04,
                                  0x01, 0x03, 0x0C, 0x00 };
                ttc_uart_send(evt, sizeof(evt));
            }
            break;

        default:
            /* 未知 HCI 命令, 返回 Command Status = Unknown HCI Command (0x01) */
            {
                uint8_t evt[] = { HCI_EVT_PACKET, HCI_EVT_CMD_STATUS, 0x04,
                                  0x01, 0x01,
                                  hci_rx_buf[1], hci_rx_buf[2]
                                };
                ttc_uart_send(evt, sizeof(evt));
            }
            break;
        }

        /* 重置缓冲区 */
        hci_rx_idx = 0;
    }
}

/*******************************************************************************
 * @brief  UART RX 回调 — 处理 HCI 命令和 AT 命令
 * @param  pData 数据指针
 * @param  len   长度
 * @return none
 ******************************************************************************/
static void ttc_ptm_uart_rx_callback(uint8_t *pData, uint16_t len)
{
    if (len == 0 || pData == NULL) {
        return;
    }

    /*
     * 判断数据包类型:
     * - 以 "AT" 开头 → AT 命令
     * - 以 0x01 开头 → HCI 命令包
     * - 其他 → HCI 命令的一部分
     */
    if (len >= 2 && pData[0] == 'A' && pData[1] == 'T') {
        /* AT 命令 — 交给 ttc_cmd 处理 */
        ttcCmd_atDecode(pData, len);
    } else {
        /* HCI 命令 — 交给 HCI 处理器 */
        ttc_ptm_hci_process(pData, len);
    }
}

/*******************************************************************************
 * @brief  PTM 初始化 — GPIO 检测 + AT 复位码检测
 * @return none
 ******************************************************************************/
void ttc_ptm_init(void)
{
    ptm_mode_flag = false;

    /* ptm_reset_code 定义在 ttc_main.c 的 noinit 段 */

#if CONFIG_PTM_TEST_AT
    /*
     * 软件复位不清除 ptm_reset_code (noinit 段特性)
     * 系统复位 (上电/引脚复位) 时该变量为随机值或 0
     *
     * RTL8762: 通过检查复位状态寄存器判断复位原因
     * 仅在上电复位时清除复位码
     */
    {
        T_SW_RESET_REASON reset_reason = get_aon_record_reset_reason();

        /*
         * 只在由 AT+PTMTEST 触发的“reset all except aon”软件复位后保留 PTM 标志。
         * 其他上电/下载/普通复位场景统一清掉，避免设备一直卡在 PTM 模式而不广播。
         */
        if (reset_reason != TTC_PTM_RESET_REASON ||
            ptm_reset_code != PTM_RESET_CODE_ENTER) {
            ptm_reset_code = PTM_RESET_CODE_EXIT;
        }
    }
#endif

#if CONFIG_PTM_TEST_GPIO
    /* GPIO 电平检测 */
    if (ttc_ptm_gpio_check()) {
        ptm_mode_flag = true;
    }
#endif

#if CONFIG_PTM_TEST_AT
    /* AT 复位码检测 */
    if (ptm_reset_code == PTM_RESET_CODE_ENTER) {
        ptm_mode_flag = true;
    }
#endif
}

/*******************************************************************************
 * @brief  PTM 主循环 — HCI-UART 桥接
 * @return none
 ******************************************************************************/
void ttc_ptm_main_loop(void)
{
    /* 设置 UART RX 回调 */
    ttc_uart_set_rx_callback(ttc_ptm_uart_rx_callback);

    /* 循环等待 UART 数据 (由中断驱动, 主循环简单等待) */
    while (1) {
        /*
         * RTL8762 RTOS 使用 os_sched_start() 后由调度器管理
         * 主循环不需要轮询, 数据由 UART 中断驱动
         * 此处的循环不会被执行到 (RTOS 接管后)
         */
        platform_delay_ms(1000);
    }
}
