/*****************************************************************************
 * @file      app_trace_control.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     线位置计算与差速 PD 控制（应用层, 不碰 GPIO/PWM）
 *
 * @history   V1.0.0 首版: 权重法线位置+PD差速+限幅        ---2026-11-12
 ******************************************************************************/
#ifndef APP_TRACE_CONTROL_H
#define APP_TRACE_CONTROL_H

#include "app_types.h"

/*************************************
 * 函数名称 ： app_trace_filter_update
 * 描述     ： 传感器帧滤波(连续N次一致才更新), 由传感器任务2ms调用
 * 输入     ： raw_mask - 本周期原始掩码
 * 输出     ： out - 滤波后传感器帧(含标志位)
 * 返回     ： 1=滤波输出有更新(可发布) 0=未稳定
 * 注意     ： 仅 trace_sensor_task 调用; 判定延迟≈3个采样周期=6ms
 **************************************/
uint8_t app_trace_filter_update(uint8_t raw_mask, TraceSample_t *out);

/*************************************
 * 函数名称 ： app_trace_calc_position
 * 描述     ： 权重法计算线位置: Σ(黑色权重)/黑色数
 * 输入     ： mask - 滤波后掩码(低4位)
 * 输出     ： 无
 * 返回     ： 位置 -3~+3, 负=线偏左; 丢线返回 0 且 *valid=0
 * 注意     ： 无副作用纯函数; 所有多探头组合走同一公式不分支复制
 **************************************/
int8_t app_trace_calc_position(uint8_t mask, uint8_t *valid);

/*************************************
 * 函数名称 ： app_trace_control_step
 * 描述     ： 10ms 控制周期一步: 位置PD→左右差速命令(限幅+斜坡前值)
 * 输入     ： sample - 最新有效传感器帧
 *            state  - 当前车辆状态(仅 RUNNING 输出非零)
 * 输出     ： cmd - 四电机命令(LF/LR同值, RF/RR同值)
 * 返回     ： 无
 * 注意     ： 仅 trace_control_task 调用; 输出经 motor_cmd_queue 传递,
 *            本函数不直接操作电机。积分项默认关闭(§5.3)。
 **************************************/
void app_trace_control_step(const TraceSample_t *sample,
                            VehicleState_t state, MotorCmd_t *cmd);

#endif /* APP_TRACE_CONTROL_H */
