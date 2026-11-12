/*****************************************************************************
 * @file      bsp_trace_sensor.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     四路数字循迹传感器原始采样实现
 *
 * @hardware  PD9=S1(最左) PD10=S2 PD11=S3 PD12=S4(最右);
 *           黑色→3.3V(读1), 白色→0V(读0)。GPIOD 基址 0x40011400(F1 RM0008)
 * @note      传感器若断线, 输入浮空读值不可靠 —— 不能视为"白色",
 *            由上层用数据新鲜度判断, 不在 BSP 猜测。
 * @history   V1.0.0 首版                                        ---2026-11-12
 ******************************************************************************/
#include "stm32f1xx_hal.h"
#include "bsp_trace_sensor.h"

/*************************************
 * 函数名称 ： bsp_trace_read_raw
 * 描述     ： 单次读 IDR, 提取 PD9~PD12 → 低4位掩码
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： bit0=S1 ~ bit3=S4, 黑色=1
 **************************************/
uint8_t bsp_trace_read_raw(void)
{
    /* 一次读取整端口 IDR: PD9→bit0, PD10→bit1, PD11→bit2, PD12→bit3 */
    /* 移位后 &0x0F 丢弃其余引脚位, 位序物理固定(线束制作后不得交换) */
    uint32_t idr = GPIOD->IDR;
    return ( uint8_t )( ( ( idr >> 9U ) & 0x0FU ) );
}
