/**
 * @file  test_mod_led.c
 * @brief 指示灯状态机测试（PC 运行，用假 GPIO 替代硬件）。
 *
 * 做法：
 *   测试文件自己实现 bsp_gpio_* 的假版本，记录每次写入的电平；
 *   然后把 mod_led.c 一起编译进来。
 *   —— 因为 mod_led 只依赖 bsp_gpio 的**接口**，换成假的实现毫无障碍。
 *
 * 这正好验证了一件事：**只要是"只依赖接口"的模块，就能在 PC 上测。**
 */
#include <stdio.h>
#include <string.h>

#include "bsp_gpio.h"
#include "mod_led.h"

/* ================= 假 GPIO 实现 ================= */
static int s_last_level = -1;
static int s_write_count = 0;
static bsp_err_e s_write_result = BSP_OK;   /* 可注入错误，用来验证"错误不被吞掉" */

bsp_err_e bsp_gpio_init(void)                       { return BSP_OK; }
bsp_err_e bsp_gpio_toggle(bsp_pin_e pin)            { (void)pin; s_last_level = !s_last_level; s_write_count++; return BSP_OK; }
int       bsp_gpio_read(bsp_pin_e pin)              { (void)pin; return 0; }

bsp_err_e bsp_gpio_write(bsp_pin_e pin, int level)
{
    (void)pin;
    s_last_level = level ? 1 : 0;
    s_write_count++;
    return s_write_result;
}
/* ================================================ */

static int s_fail = 0;

#define CHECK(cond, msg)                                    \
    do {                                                    \
        if (cond) {                                         \
            printf("  [ok]   %s\n", (msg));                 \
        } else {                                            \
            printf("  [FAIL] %s\n", (msg));                 \
            s_fail++;                                       \
        }                                                   \
    } while (0)

#define RESET() do { s_last_level = -1; s_write_count = 0; } while (0)

int main(void)
{
    printf("== test_mod_led ==\n");

    /* 1. 初始化后应当是灭的 */
    RESET();
    (void)mod_led_init();
    CHECK(s_last_level == 0, "init 后 LED 灭");

    /* 2. 常亮 / 常灭 */
    RESET();
    (void)mod_led_set_mode(MOD_LED_ON);
    CHECK(s_last_level == 1, "ON 模式立即点亮");
    CHECK(mod_led_get_mode() == MOD_LED_ON, "模式查询正确");

    RESET();
    (void)mod_led_set_mode(MOD_LED_OFF);
    CHECK(s_last_level == 0, "OFF 模式立即熄灭");

    /* 3. 常亮模式下 tick 不该改变电平 */
    RESET();
    (void)mod_led_set_mode(MOD_LED_ON);
    s_write_count = 0;
    mod_led_tick(1000);
    CHECK(s_write_count == 0, "常亮模式下 tick 不写 GPIO（不浪费总线）");

    /* 4. 慢闪：500ms 翻转一次 */
    RESET();
    (void)mod_led_set_mode(MOD_LED_BLINK_SLOW);
    s_write_count = 0;
    mod_led_tick(400);
    CHECK(s_write_count == 0, "400ms 还没到，不翻转");
    mod_led_tick(100);              /* 累计 500 */
    CHECK(s_write_count == 1 && s_last_level == 1, "500ms 翻转一次 -> 亮");
    mod_led_tick(500);
    CHECK(s_write_count == 2 && s_last_level == 0, "再 500ms -> 灭");

    /* 5. 快闪：100ms 翻转一次 */
    RESET();
    (void)mod_led_set_mode(MOD_LED_BLINK_FAST);
    s_write_count = 0;
    mod_led_tick(99);
    CHECK(s_write_count == 0, "快闪 99ms 不翻转");
    mod_led_tick(1);
    CHECK(s_write_count == 1, "快闪 100ms 翻转");

    /* 6. 多段累加等价于一次大步长 */
    RESET();
    (void)mod_led_set_mode(MOD_LED_BLINK_SLOW);
    s_write_count = 0;
    {
        int i;
        for (i = 0; i < 50; i++) { mod_led_tick(10); }   /* 50 次 10ms = 500ms */
    }
    CHECK(s_write_count == 1 && s_last_level == 1, "50 次 10ms 累计 = 500ms，翻转一次");

    /* 7. 参数校验 */
    CHECK(mod_led_set_mode((mod_led_mode_e)99) == BSP_ERR_PARAM, "非法模式被拒绝");

    /* 8. 模式切换会重置计时，不会带着旧进度 */
    RESET();
    (void)mod_led_set_mode(MOD_LED_BLINK_SLOW);
    mod_led_tick(400);                       /* 差 100ms 就要翻转 */
    (void)mod_led_set_mode(MOD_LED_ON);      /* 切走 */
    (void)mod_led_set_mode(MOD_LED_BLINK_SLOW);  /* 再切回 */
    s_write_count = 0;
    mod_led_tick(400);
    CHECK(s_write_count == 0, "切回后计时从 0 开始，400ms 不翻转");

    /* 9. 回归：GPIO 未初始化时，mod_led 必须把错误传出来，不能静默失败
     *    （2026-12-07 真机踩过：main 漏了 bsp_gpio_init，灯死活不闪且无报错） */
    s_write_result = BSP_ERR_STATE;
    CHECK(mod_led_init() == BSP_ERR_STATE, "GPIO 报错时 mod_led_init 返回同一错误（不静默）");
    CHECK(mod_led_set_mode(MOD_LED_ON) == BSP_ERR_STATE, "GPIO 报错时 set_mode 也把错误传出来");
    s_write_result = BSP_OK;

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
