/**
 * @file  test_bsp_err.c
 * @brief bsp_err 的 PC 端单元测试（不依赖任何硬件/HAL）。
 *
 * 运行：见 Tests/host/build.ps1
 * 判据：退出码 0 = 全部通过；非 0 = 有失败项。
 */
#include <stdio.h>
#include <string.h>

#include "bsp_err.h"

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

int main(void)
{
    static const bsp_err_e all[] = {
        BSP_OK, BSP_ERR_PARAM, BSP_ERR_STATE, BSP_ERR_TIMEOUT, BSP_ERR_BUSY,
        BSP_ERR_IO, BSP_ERR_CRC, BSP_ERR_NOMEM, BSP_ERR_NODEV
    };
    const int n = (int)(sizeof(all) / sizeof(all[0]));
    char seen[9][32];
    int  i, j;

    printf("== test_bsp_err ==\n");

    /* 1. 每个错误码都能转成非空字符串 */
    for (i = 0; i < n; i++) {
        const char *s = bsp_err_str(all[i]);
        CHECK(s != NULL && s[0] != '\0', "错误码转字符串非空");
        if (s != NULL && i < 9) {
            strncpy(seen[i], s, sizeof(seen[i]) - 1);
            seen[i][sizeof(seen[i]) - 1] = '\0';
        }
    }

    /* 2. 字符串互不相同（防止复制粘贴写重） */
    {
        int dup = 0;
        for (i = 0; i < n; i++) {
            for (j = i + 1; j < n; j++) {
                if (strcmp(seen[i], seen[j]) == 0) { dup++; }
            }
        }
        CHECK(dup == 0, "9 个错误码字符串互不重复");
    }

    /* 3. 具体映射 */
    CHECK(strcmp(bsp_err_str(BSP_OK), "ok") == 0,          "BSP_OK -> \"ok\"");
    CHECK(strcmp(bsp_err_str(BSP_ERR_TIMEOUT), "timeout") == 0, "TIMEOUT -> \"timeout\"");

    /* 4. 未知值不许返回 NULL（否则日志里会崩） */
    CHECK(bsp_err_str((bsp_err_e)(-99)) != NULL, "未知错误码不返回 NULL");

    /* 5. is_ok 语义 */
    CHECK(bsp_err_is_ok(BSP_OK) == 1,        "BSP_OK 判定为成功");
    CHECK(bsp_err_is_ok(BSP_ERR_IO) == 0,    "BSP_ERR_IO 判定为失败");
    CHECK(bsp_err_is_ok((bsp_err_e)(-99)) == 0, "未知值判定为失败");

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
