/**
 * @file    bsp_err.c
 * @brief   错误码 → 字符串。可在 PC 上编译（不依赖 HAL），便于单元测试。
 */
#include "bsp_err.h"

const char *bsp_err_str(bsp_err_e e)
{
    switch (e) {
    case BSP_OK:          return "ok";
    case BSP_ERR_PARAM:   return "invalid param";
    case BSP_ERR_STATE:   return "invalid state";
    case BSP_ERR_TIMEOUT: return "timeout";
    case BSP_ERR_BUSY:    return "busy";
    case BSP_ERR_IO:      return "io error";
    case BSP_ERR_CRC:     return "crc error";
    case BSP_ERR_NOMEM:   return "no memory";
    case BSP_ERR_NODEV:   return "no device";
    default:              return "unknown error";
    }
}

int bsp_err_is_ok(bsp_err_e e)
{
    return (e == BSP_OK) ? 1 : 0;
}
