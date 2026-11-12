/*****************************************************************************
 * @file      bsp_trace_sensor.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     四路数字循迹传感器采样接口（轮询, 不用EXTI）
 *
 * @hardware  S1=PD9(最左) S2=PD10 S3=PD11 S4=PD12(最右);
 *           黑色=3.3V=1, 白色=0V=0; 无上下拉输入(推挽输出模块)
 * @history   V1.0.0 首版: IDR单次读取+位序固定          ---2026-11-12
 ******************************************************************************/
#ifndef BSP_TRACE_SENSOR_H
#define BSP_TRACE_SENSOR_H

#include "app_types.h"

/* 探头位掩码: bit0=S1最左 ~ bit3=S4最右, 与接线一一对应禁止换序 */
#define TRACE_S1_MASK  ( ( uint8_t )( 1U << 0U ) )
#define TRACE_S2_MASK  ( ( uint8_t )( 1U << 1U ) )
#define TRACE_S3_MASK  ( ( uint8_t )( 1U << 2U ) )
#define TRACE_S4_MASK  ( ( uint8_t )( 1U << 3U ) )

/*************************************
 * 函数名称 ： bsp_trace_read_raw
 * 描述     ： 一次读取 GPIOD->IDR 提取 PD9~PD12 四路探头原始状态
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 低4位掩码, bit0=S1(最左)~bit3=S4(最右), 黑色=1
 * 注意     ： 单次读 IDR 保证四路是同一采样时刻的快照,
 *            避免逐脚读取造成一帧数据跨越两个采样时刻（§3.4）
 **************************************/
uint8_t bsp_trace_read_raw(void);

#endif /* BSP_TRACE_SENSOR_H */
