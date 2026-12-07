/**
 * @file    bsp_err.h
 * @brief   统一错误码。整个框架的所有 API 都用它返回结果。
 * @note    Interface 层：禁止 include 任何 HAL 头文件。
 */
#ifndef BSP_ERR_H
#define BSP_ERR_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BSP_OK          =  0,   /**< 成功 */
    BSP_ERR_PARAM   = -1,   /**< 参数非法：空指针、长度越界、通道号不存在 */
    BSP_ERR_STATE   = -2,   /**< 状态错误：未 init 就调用、重复 init */
    BSP_ERR_TIMEOUT = -3,   /**< 超时：等不到总线/设备响应 */
    BSP_ERR_BUSY    = -4,   /**< 忙：上一次传输还没结束（IT/DMA 场景） */
    BSP_ERR_IO      = -5,   /**< 底层失败：HAL 返回 != HAL_OK */
    BSP_ERR_CRC     = -6,   /**< 校验失败：收到的数据不可信 */
    BSP_ERR_NOMEM   = -7,   /**< 缓冲区不足 */
    BSP_ERR_NODEV   = -8    /**< 设备无应答：地址没人回 ACK */
} bsp_err_e;

/** @brief 错误码转字符串，日志用。永不返回 NULL。 */
const char *bsp_err_str(bsp_err_e e);

/** @brief 是否成功（e == BSP_OK）。 */
int bsp_err_is_ok(bsp_err_e e);

#ifdef __cplusplus
}
#endif

#endif /* BSP_ERR_H */
