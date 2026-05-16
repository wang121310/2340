/*******************************************************************************
 * @file      ttc_io.c
 * @brief     TTC GPIO 回路测试模块
 *
 * @details   验证 GPIO 引脚焊接和电气连通性。测试原理:
 *           1. 测试治具将输出引脚 (IO_TEST_OUT_PIN_x) 与输入引脚 (IO_TEST_IN_PIN_x)
 *              物理短接形成回路
 *           2. 芯片先输出高电平 → 读取输入是否为高
 *           3. 再输出低电平 → 读取输入是否为低
 *           4. 两步都匹配则该 IO 回路通过
 *
 *           当前支持 4 路 IO 测试:
 *             OUT_PIN_0 (P2_0) <-> IN_PIN_0 (P2_4)
 *             OUT_PIN_1 (P2_1) <-> IN_PIN_1 (P2_5)
 *             OUT_PIN_2 (P2_2) <-> IN_PIN_2 (P2_6)
 *             OUT_PIN_3 (P2_3) <-> IN_PIN_3 (P2_7)
 *
 * @version   1.0.0
 * @date      2026-05-12
 * @author
 * - TTC
 ******************************************************************************/

/*******************************************************************************
 * INCLUDES
 */
#include "rtl876x_gpio.h"
#include "rtl876x_rcc.h"
#include "rtl876x_pinmux.h"
#include "platform_utils.h"
#include "ttc_config.h"
#include "ttc_cmd.h"
#include "ttc_io.h"

/*******************************************************************************
 * TYPEDEFS
 */

/**
 * @brief IO 测试引脚对描述
 */
typedef struct {
    uint8_t out_pin;    //!< 输出引脚编号 (如 P2_0)
    uint8_t in_pin;     //!< 输入引脚编号 (如 P2_4)
    uint8_t mask;       //!< 掩码位 (TTC_IO_PIN_0 ~ TTC_IO_PIN_3)
} ttc_io_pin_t;

/*******************************************************************************
* LOCAL VARIABLES
*/

/**
 * @brief IO 测试引脚对表 (由 board.h 中的宏定义决定具体引脚)
 */
static const ttc_io_pin_t ttc_io_pins[] = {
    { IO_TEST_OUT_PIN_0, IO_TEST_IN_PIN_0, TTC_IO_PIN_0 },
    { IO_TEST_OUT_PIN_1, IO_TEST_IN_PIN_1, TTC_IO_PIN_1 },
    { IO_TEST_OUT_PIN_2, IO_TEST_IN_PIN_2, TTC_IO_PIN_2 },
    { IO_TEST_OUT_PIN_3, IO_TEST_IN_PIN_3, TTC_IO_PIN_3 },
};
#define TTC_IO_PIN_COUNT  (sizeof(ttc_io_pins) / sizeof(ttc_io_pins[0]))

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  初始化一对 IO 测试引脚
 *         输出引脚: 配置为推挽输出，初始低电平
 *         输入引脚: 配置为浮空输入
 * @param  pin  IO 测试引脚对指针
 * @return none
 ******************************************************************************/
static void ttc_io_pin_pair_init(const ttc_io_pin_t *pin)
{
    /* 输出引脚: 推挽输出，初始低电平 */
    Pinmux_Config(pin->out_pin, DWGPIO);
    Pad_Config(pin->out_pin, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_LOW);

    GPIO_InitTypeDef gpio_out;
    GPIO_StructInit(&gpio_out);
    gpio_out.GPIO_Pin  = GPIO_GetPin(pin->out_pin);
    gpio_out.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_Init(&gpio_out);

    /* 输入引脚: 浮空输入 */
    Pinmux_Config(pin->in_pin, DWGPIO);
    Pad_Config(pin->in_pin, PAD_PINMUX_MODE, PAD_IS_PWRON,
               PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);

    GPIO_InitTypeDef gpio_in;
    GPIO_StructInit(&gpio_in);
    gpio_in.GPIO_Pin  = GPIO_GetPin(pin->in_pin);
    gpio_in.GPIO_Mode = GPIO_Mode_IN;
    GPIO_Init(&gpio_in);
}

/*******************************************************************************
 * @brief  测试单个 IO 回路
 *         1. 输出高 (Bit_SET) → platform_delay_us(100) → 读输入, 期望=1
 *         2. 输出低 (Bit_RESET) → platform_delay_us(100) → 读输入, 期望=0
 *         任一步不匹配即返回失败
 * @param  pin  IO 测试引脚对指针
 * @return TTC_RESULT_PASS (通过) / TTC_RESULT_FAIL (失败)
 ******************************************************************************/
static uint8_t ttc_io_test_single(const ttc_io_pin_t *pin)
{
    uint32_t out_pin_mask = GPIO_GetPin(pin->out_pin);
    uint32_t in_pin_mask  = GPIO_GetPin(pin->in_pin);

    /* 输出高 → 等待稳定 → 读输入 (期望高) */
    GPIO_WriteBit(out_pin_mask, Bit_SET);
    platform_delay_us(100);
    if (GPIO_ReadInputDataBit(in_pin_mask) != 1) {
        GPIO_WriteBit(out_pin_mask, Bit_RESET);
        return TTC_RESULT_FAIL;
    }

    /* 输出低 → 等待稳定 → 读输入 (期望低) */
    GPIO_WriteBit(out_pin_mask, Bit_RESET);
    platform_delay_us(100);
    if (GPIO_ReadInputDataBit(in_pin_mask) != 0) {
        return TTC_RESULT_FAIL;
    }

    return TTC_RESULT_PASS;
}

/*******************************************************************************
 * @brief  GPIO IO 回路测试 (批量)
 *         遍历 ttc_io_pins[] 表，对 pin_mask 中指定的引脚对依次进行回路测试。
 *         失败的引脚掩码通过 fail_mask 输出。
 * @param  pin_mask   待测试引脚掩码 (bit0=PIN0, bit1=PIN1...)
 *                    例: 0x0F=全部4路, 0x01=仅PIN0
 * @param  fail_mask  输出: 失败的引脚位掩码 (1=失败), 可为 NULL
 * @return TTC_RESULT_PASS (全部通过) / TTC_RESULT_FAIL (有引脚失败)
 ******************************************************************************/
uint8_t ttc_io_test(uint8_t pin_mask, uint8_t *fail_mask)
{
    uint8_t all_pass = TTC_RESULT_PASS;
    uint8_t failed   = 0;
    int     i;

    RCC_PeriphClockCmd(APBPeriph_GPIO, APBPeriph_GPIO_CLOCK, ENABLE);

    for (i = 0; i < TTC_IO_PIN_COUNT; i++) {
        if (pin_mask & ttc_io_pins[i].mask) {
            ttc_io_pin_pair_init(&ttc_io_pins[i]);

            if (ttc_io_test_single(&ttc_io_pins[i]) != TTC_RESULT_PASS) {
                failed  |= ttc_io_pins[i].mask;
                all_pass = TTC_RESULT_FAIL;
            }
        }
    }

    if (fail_mask) {
        *fail_mask = failed;
    }

    return all_pass;
}
