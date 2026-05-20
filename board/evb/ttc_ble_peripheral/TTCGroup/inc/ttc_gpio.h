/*******************************************************************************
 * @file      ttc_gpio.h
 * @brief     TTC GPIO 驱动 — 初始化/读写/中断
 *
 * @version   1.0.0
 * @date      2026-05-15
 ******************************************************************************/

#ifndef TTC_GPIO_H
#define TTC_GPIO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/*******************************************************************************
 * GPIO 模式定义
 ******************************************************************************/
typedef enum {
    GPIO_MODE_INPUT_PULLUP,          /* 上拉输入 */
    GPIO_MODE_INPUT_PULLDOWN,        /* 下拉输入 */
    GPIO_MODE_INPUT_NOPULL,          /* 浮空输入 */
    GPIO_MODE_OUTPUT_PP,             /* 推挽输出 */
    GPIO_MODE_OUTPUT_OD,             /* 开漏输出 */
} ttc_gpio_mode_t;

/*******************************************************************************
 * GPIO 中断边沿
 ******************************************************************************/
typedef enum {
    GPIO_INT_NONE,                   /* 无中断 */
    GPIO_INT_RISING,                 /* 上升沿 */
    GPIO_INT_FALLING,                /* 下降沿 */
    GPIO_INT_BOTH,                   /* 双边沿 */
} ttc_gpio_int_edge_t;

/*******************************************************************************
 * GPIO 中断回调类型
 ******************************************************************************/
typedef void (*ttc_gpio_callback_t)(uint8_t pin);

/*******************************************************************************
 * FUNCTIONS
 ******************************************************************************/

void ttc_gpio_init(void);
void ttc_gpio_init_pin(uint8_t pin, ttc_gpio_mode_t mode);
uint8_t ttc_gpio_read(uint8_t pin);
void ttc_gpio_write(uint8_t pin, uint8_t level);
void ttc_gpio_set_int(uint8_t pin, ttc_gpio_int_edge_t edge, ttc_gpio_callback_t cb);
uint32_t ttc_gpio_get_bit_mask(void);
void ttc_gpio_set_level_mask(uint32_t level_mask);
uint32_t ttc_gpio_get_level_mask(void);
void ttc_gpio_set_dir_mask(uint32_t dir_mask);
uint32_t ttc_gpio_get_dir_mask(void);

#ifdef __cplusplus
}
#endif

#endif /* TTC_GPIO_H */
