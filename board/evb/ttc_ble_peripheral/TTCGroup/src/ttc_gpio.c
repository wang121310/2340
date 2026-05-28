/*******************************************************************************
 * @file ttc_gpio.c
 *
 * @brief TTC GPIO 驱动 — RTL8762 实现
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
#include <stddef.h>
#include "rtl876x_gpio.h"
#include "rtl876x_pinmux.h"
#include "ttc_config.h"
#include "ttc_gpio.h"

/*******************************************************************************
* GLOBAL VARIABLES
*/

/*******************************************************************************
* LOCAL VARIABLES
*/

/** @brief 已初始化的 GPIO 位掩码 */
static uint32_t gpio_used_mask = 0;

/** @brief GPIO 方向/电平缓存, 便于 AT+DIR / AT+IO 读取 */
static uint32_t gpio_dir_mask = 0;
static uint32_t gpio_level_mask = 0;

/* 按治具图默认纳入 GPIO 测试的引脚，显式排除 RX/TX/WAKEUP。 */
#define TTC_GPIO_FACTORY_TEST_MASK   ((1UL << P1_0)        | \
                                      (1UL << P1_1)        | \
                                      (1UL << P3_2)        | \
                                      (1UL << P2_6)        | \
                                      (1UL << P2_5)        | \
                                      (1UL << P2_4)        | \
                                      (1UL << P0_3)        | \
                                      (1UL << P2_2))

/*******************************************************************************
 * FUNCTIONS
 */

/*******************************************************************************
 * @brief  初始化所有 GPIO
 * @return none
 ******************************************************************************/
void ttc_gpio_init(void)
{
    gpio_used_mask = TTC_GPIO_FACTORY_TEST_MASK;
    gpio_dir_mask = 0;
    gpio_level_mask = 0;
}

/*******************************************************************************
 * @brief  初始化单个 GPIO 引脚
 * @param  pin  引脚号
 * @param  mode 模式
 * @return none
 ******************************************************************************/
void ttc_gpio_init_pin(uint8_t pin, ttc_gpio_mode_t mode)
{
    if (pin >= GPIO_NUM_MAX) {
        return;
    }

    /* 配置引脚功能为 GPIO */
    Pinmux_Config(pin, DWGPIO);

    /* 配置 PAD 属性和 GPIO 模式 */
    switch (mode) {
    case GPIO_MODE_INPUT_PULLUP:
        Pad_Config(pin, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_LOW);
        break;

    case GPIO_MODE_INPUT_PULLDOWN:
        Pad_Config(pin, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_DOWN, PAD_OUT_DISABLE, PAD_OUT_LOW);
        break;

    case GPIO_MODE_INPUT_NOPULL:
        Pad_Config(pin, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_NONE, PAD_OUT_DISABLE, PAD_OUT_LOW);
        break;

    case GPIO_MODE_OUTPUT_PP:
        Pad_Config(pin, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_LOW);
        break;

    case GPIO_MODE_OUTPUT_OD:
        Pad_Config(pin, PAD_PINMUX_MODE, PAD_IS_PWRON,
                   PAD_PULL_NONE, PAD_OUT_ENABLE, PAD_OUT_LOW);
        break;

    default:
        return;
    }

    /* GPIO 寄存器配置 */
    GPIO_InitTypeDef gpio_init;
    GPIO_StructInit(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(pin);

    if (mode == GPIO_MODE_INPUT_PULLUP || mode == GPIO_MODE_INPUT_PULLDOWN ||
        mode == GPIO_MODE_INPUT_NOPULL) {
        gpio_init.GPIO_Mode = GPIO_Mode_IN;
        gpio_dir_mask &= ~(1UL << pin);
    } else {
        gpio_init.GPIO_Mode = GPIO_Mode_OUT;
        gpio_dir_mask |= (1UL << pin);
    }

    GPIO_Init(&gpio_init);

    gpio_used_mask |= (1UL << pin);
}

/*******************************************************************************
 * @brief  读 GPIO 输入电平
 * @param  pin 引脚号
 * @return 1=高电平, 0=低电平
 ******************************************************************************/
uint8_t ttc_gpio_read(uint8_t pin)
{
    if (pin >= GPIO_NUM_MAX) {
        return 0;
    }
    return (GPIO_ReadInputDataBit(GPIO_GetPin(pin)) == SET) ? 1 : 0;
}

/*******************************************************************************
 * @brief  写 GPIO 输出电平
 * @param  pin   引脚号
 * @param  level 电平
 * @return none
 ******************************************************************************/
void ttc_gpio_write(uint8_t pin, uint8_t level)
{
    if (pin >= GPIO_NUM_MAX) {
        return;
    }
    GPIO_WriteBit(GPIO_GetPin(pin), (BitAction)(level ? SET : RESET));
    if (level) {
        gpio_level_mask |= (1UL << pin);
    } else {
        gpio_level_mask &= ~(1UL << pin);
    }
}

/*******************************************************************************
 * @brief  配置 GPIO 中断
 * @param  pin  引脚号
 * @param  edge 边沿
 * @param  cb   回调函数
 * @return none
 ******************************************************************************/
void ttc_gpio_set_int(uint8_t pin, ttc_gpio_int_edge_t edge, ttc_gpio_callback_t cb)
{
    if (pin >= GPIO_NUM_MAX) {
        return;
    }
    (void)cb;

    GPIO_InitTypeDef gpio_init;
    GPIO_StructInit(&gpio_init);
    gpio_init.GPIO_Pin = GPIO_GetPin(pin);
    gpio_init.GPIO_Mode = GPIO_Mode_IN;

    if (edge == GPIO_INT_NONE) {
        gpio_init.GPIO_ITCmd = DISABLE;
    } else {
        gpio_init.GPIO_ITCmd = ENABLE;
        gpio_init.GPIO_ITDebounce = GPIO_INT_DEBOUNCE_ENABLE;

        switch (edge) {
        case GPIO_INT_RISING:
            gpio_init.GPIO_ITTrigger = GPIO_INT_Trigger_EDGE;
            gpio_init.GPIO_ITPolarity = GPIO_INT_POLARITY_ACTIVE_HIGH;
            break;
        case GPIO_INT_FALLING:
            gpio_init.GPIO_ITTrigger = GPIO_INT_Trigger_EDGE;
            gpio_init.GPIO_ITPolarity = GPIO_INT_POLARITY_ACTIVE_LOW;
            break;
        case GPIO_INT_BOTH:
            gpio_init.GPIO_ITTrigger = GPIO_INT_BOTH_EDGE;
            break;
        default:
            break;
        }
    }

    GPIO_Init(&gpio_init);
}

/*******************************************************************************
 * @brief  获取已使用 GPIO 位掩码
 * @return 位掩码
 ******************************************************************************/
uint32_t ttc_gpio_get_bit_mask(void)
{
    return gpio_used_mask;
}

/*******************************************************************************
 * @brief  批量设置 GPIO 输出电平
 * @param  level_mask 电平掩码
 * @return none
 ******************************************************************************/
void ttc_gpio_set_level_mask(uint32_t level_mask)
{
    for (uint8_t pin = 0; pin < GPIO_NUM_MAX; pin++) {
        if (gpio_used_mask & (1UL << pin)) {
            ttc_gpio_write(pin, (level_mask & (1UL << pin)) ? 1 : 0);
        }
    }
}

/*******************************************************************************
 * @brief  批量读取 GPIO 电平
 * @return 电平掩码
 ******************************************************************************/
uint32_t ttc_gpio_get_level_mask(void)
{
    uint32_t level_mask = 0;

    for (uint8_t pin = 0; pin < GPIO_NUM_MAX; pin++) {
        if (gpio_used_mask & (1UL << pin)) {
            if (ttc_gpio_read(pin)) {
                level_mask |= (1UL << pin);
            }
        }
    }

    gpio_level_mask = level_mask;
    return level_mask;
}

/*******************************************************************************
 * @brief  批量设置 GPIO 方向
 * @param  dir_mask 方向掩码
 * @return none
 ******************************************************************************/
void ttc_gpio_set_dir_mask(uint32_t dir_mask)
{
    for (uint8_t pin = 0; pin < GPIO_NUM_MAX; pin++) {
        if (gpio_used_mask & (1UL << pin)) {
            ttc_gpio_init_pin(pin, (dir_mask & (1UL << pin)) ?
                                   GPIO_MODE_OUTPUT_PP :
                                   GPIO_MODE_INPUT_PULLUP);
            if (dir_mask & (1UL << pin)) {
                ttc_gpio_write(pin, (gpio_level_mask & (1UL << pin)) ? 1 : 0);
            }
        }
    }

    gpio_dir_mask = dir_mask & gpio_used_mask;
}

/*******************************************************************************
 * @brief  获取 GPIO 方向掩码
 * @return 方向掩码
 ******************************************************************************/
uint32_t ttc_gpio_get_dir_mask(void)
{
    return gpio_dir_mask;
}
