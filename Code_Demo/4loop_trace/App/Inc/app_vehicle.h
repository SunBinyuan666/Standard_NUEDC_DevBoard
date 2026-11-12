/*****************************************************************************
 * @file      app_vehicle.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     车辆状态机接口（BOOT_SAFE/IDLE/RUNNING/LINE_LOST/FAULT）
 *
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#ifndef APP_VEHICLE_H
#define APP_VEHICLE_H

#include "app_types.h"

/* 车辆事件组位(停止/故障锁存到状态机处理完成, §6.2 第3条) */
#define VEH_EVT_START    0x01U   /* SW2 按下沿 */
#define VEH_EVT_STOP     0x02U   /* SW3 按下沿(优先) */
#define VEH_EVT_LOST     0x04U   /* 持续丢线超时 */
#define VEH_EVT_ALLBLK   0x08U   /* 持续全黑超时 */
#define VEH_EVT_FAULT    0x10U   /* 故障(锁存) */

/*************************************
 * 函数名称 ： app_vehicle_get_state
 * 描述     ： 读当前车辆状态(用于LED/日志/控制任务)
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 当前 VehicleState_t
 * 注意     ： 状态量由控制任务独占写, 其余任务只读;
 *            单枚举读取在 CM3 上原子, 无需加锁
 **************************************/
VehicleState_t app_vehicle_get_state(void);

/*************************************
 * 函数名称 ： app_vehicle_set_state
 * 描述     ： 写车辆状态(仅控制任务调用)
 * 输入     ： state - 目标状态
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_vehicle_set_state(VehicleState_t state);

/*************************************
 * 函数名称 ： app_vehicle_get_fault
 * 描述     ： 读锁存故障码
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： FaultCode_t, FAULT_NONE=无故障
 **************************************/
FaultCode_t app_vehicle_get_fault(void);

/*************************************
 * 函数名称 ： app_vehicle_set_fault
 * 描述     ： 锁存故障码并置 FAULT 状态(一旦锁存不自动恢复, §5.5)
 * 输入     ： fault - 故障码
 * 输出     ： 无
 * 返回     ： 无
 **************************************/
void app_vehicle_set_fault(FaultCode_t fault);

#endif /* APP_VEHICLE_H */
