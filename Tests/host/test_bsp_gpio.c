/**
 * @file  test_bsp_gpio.c
 * @brief GPIO 抽象层测试：验证「逻辑引脚名 → 物理引脚」这层翻译是否正确。
 *
 * 被测对象：`BSP/Driver/stm32f1xx/bsp_gpio_f1.c` + `bsp_gpio.h`
 *
 * 做法：
 *   本文件自己提供 HAL_GPIO_* 的假实现（记录最后一次写入的电平）和一张测试用 pin 表，
 *   然后把真实的 bsp_gpio_f1.c 编进来。
 *
 * 重点验证三件容易错的事：
 *   1. **active_low 反相**：LED0 是低电平点亮，`write(pin, 1)` 必须输出低电平
 *   2. **无效/未映射引脚**要返回错误，而不是踩野指针
 *   3. **read 的有效性语义**：按键按下接地，低电平应返回 1
 */
#include <stdio.h>
#include <string.h>

#include "main.h"
#include "bsp_gpio.h"
#include "bsp_port.h"

/* ================= 假 HAL ================= */
static struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
    int           level;      /* 记录最后一次写入：0/1 */
    int           toggles;
    int           read_value; /* ReadPin 返回值 */
} g_fake;

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
    g_fake.port  = port;
    g_fake.pin   = pin;
    g_fake.level = (state == GPIO_PIN_SET) ? 1 : 0;
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin)
{
    (void)port; (void)pin;
    return g_fake.read_value ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

void HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin)
{
    (void)port; (void)pin;
    g_fake.toggles++;
}

/* ================= 假 port 表 ================= */
/* bsp_gpio_f1.c 只用到 board_name 和 pin 表 */
const bsp_port_t g_bsp_port = {
    .tick_htim  = 0,
    .tick_irqn  = 0,
    .log_huart  = 0,
    .i2c1_hi2c  = 0,
    .can1_hcan  = 0,
    .led_port   = GPIOC,
    .led_pin    = GPIO_PIN_13,
    .board_name = "TEST",
};

/* LED0: 低电平点亮（active_low=1）；KEY0: 按下接地（active_low=1）；KEY1: 未映射 */
const bsp_pin_map_t g_bsp_pin_map[BSP_PIN_MAX] = {
    [BSP_PIN_LED0] = { GPIOC, GPIO_PIN_13, 1u },
    [BSP_PIN_LED1] = { GPIOB, GPIO_PIN_5,  0u },
    [BSP_PIN_KEY0] = { GPIOA, GPIO_PIN_0,  1u },
    [BSP_PIN_KEY1] = { 0,     0u,          0u }
};

/* ================= 断言宏 ================= */
static int s_fail = 0;

#define CHECK(cond, msg)                                    \
    do {                                                    \
        if (cond) { printf("  [ok]   %s\n", (msg)); }        \
        else      { printf("  [FAIL] %s\n", (msg)); s_fail++; } \
    } while (0)

int main(void)
{
    bsp_err_e e;

    printf("== test_bsp_gpio ==\n");

    /* 1. 初始化 */
    memset(&g_fake, 0, sizeof(g_fake));
    CHECK(bsp_gpio_init() == BSP_OK, "init 返回 BSP_OK");

    /* 2. active_low=1 的 LED：逻辑 1 应该输出低电平 */
    memset(&g_fake, 0, sizeof(g_fake));
    e = bsp_gpio_write(BSP_PIN_LED0, 1);
    CHECK(e == BSP_OK, "write(LED0, 1) 返回 BSP_OK");
    CHECK(g_fake.level == 0, "LED0 低电平点亮：逻辑 1 -> 输出 0");
    CHECK(g_fake.port == GPIOC && g_fake.pin == GPIO_PIN_13, "LED0 映射到 PC13");

    /* 3. 逻辑 0 应该输出高电平 */
    memset(&g_fake, 0, sizeof(g_fake));
    (void)bsp_gpio_write(BSP_PIN_LED0, 0);
    CHECK(g_fake.level == 1, "LED0：逻辑 0 -> 输出 1（熄灭）");

    /* 4. active_low=0 的引脚：逻辑电平直通 */
    memset(&g_fake, 0, sizeof(g_fake));
    (void)bsp_gpio_write(BSP_PIN_LED1, 1);
    CHECK(g_fake.level == 1, "LED1 (active_low=0)：逻辑 1 -> 输出 1");
    (void)bsp_gpio_write(BSP_PIN_LED1, 0);
    CHECK(g_fake.level == 0, "LED1 (active_low=0)：逻辑 0 -> 输出 0");

    /* 5. read：按键按下接地（低电平）应返回"有效"=1 */
    g_fake.read_value = 0;      /* 硬件读到低电平 */
    CHECK(bsp_gpio_read(BSP_PIN_KEY0) == 1, "KEY0 低电平 -> read 返回 1（按下）");
    g_fake.read_value = 1;      /* 硬件读到高电平 */
    CHECK(bsp_gpio_read(BSP_PIN_KEY0) == 0, "KEY0 高电平 -> read 返回 0（松开）");

    /* 6. 越界引脚要报错，不能踩野指针 */
    CHECK(bsp_gpio_write((bsp_pin_e)99, 1) == BSP_ERR_PARAM, "越界引脚 write 返回 BSP_ERR_PARAM");
    CHECK(bsp_gpio_toggle((bsp_pin_e)99) == BSP_ERR_PARAM, "越界引脚 toggle 返回 BSP_ERR_PARAM");
    CHECK(bsp_gpio_read((bsp_pin_e)99) == 0, "越界引脚 read 返回 0（不崩）");

    /* 7. 未映射引脚（port == NULL）也应报错 */
    memset(&g_fake, 0, sizeof(g_fake));
    CHECK(bsp_gpio_write(BSP_PIN_KEY1, 1) == BSP_ERR_PARAM, "未映射引脚 write 返回 BSP_ERR_PARAM");
    CHECK(bsp_gpio_toggle(BSP_PIN_KEY1) == BSP_ERR_PARAM, "未映射引脚 toggle 返回 BSP_ERR_PARAM");
    CHECK(g_fake.level == 0 && g_fake.toggles == 0, "未映射引脚没有触碰硬件");

    /* 8. toggle 会调到 HAL */
    memset(&g_fake, 0, sizeof(g_fake));
    e = bsp_gpio_toggle(BSP_PIN_LED0);
    CHECK(e == BSP_OK && g_fake.toggles == 1, "toggle 调用一次 HAL_GPIO_TogglePin");

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
