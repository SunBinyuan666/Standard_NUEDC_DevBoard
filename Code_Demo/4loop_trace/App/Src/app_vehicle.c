/*****************************************************************************
 * @file      app_vehicle.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     车辆状态机与故障锁存实现
 *
 * @note      状态迁移图(§5.5):
 *           BOOT_SAFE→IDLE(自检过)→RUNNING(SW2+条件)→IDLE(SW3)
 *                                    →LINE_LOST(丢线)→IDLE(SW2)
 *                                    →FAULT(锁存, 仅复位解除)
 *           状态由 trace_control_task 独占写, get 接口给只读者。
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#include "app_vehicle.h"

/* 共享状态: 控制任务写, 电机/UI/日志任务读。
 * 单字访问 CM3 原子; 枚举语义简单, 不需互斥量(volatile 见 ISR 说明) */
static VehicleState_t g_state = VEHICLE_BOOT_SAFE;
static FaultCode_t    g_fault = FAULT_NONE;

/*************************************
 * 函数名称 ： app_vehicle_get_state
 * 描述     ： 读当前状态
 **************************************/
VehicleState_t app_vehicle_get_state(void)
{
    return g_state;
}

/*************************************
 * 函数名称 ： app_vehicle_set_state
 * 描述     ： 写状态(仅控制任务)
 **************************************/
void app_vehicle_set_state(VehicleState_t state)
{
    g_state = state;
}

/*************************************
 * 函数名称 ： app_vehicle_get_fault
 * 描述     ： 读锁存故障码
 **************************************/
FaultCode_t app_vehicle_get_fault(void)
{
    return g_fault;
}

/*************************************
 * 函数名称 ： app_vehicle_set_fault
 * 描述     ： 锁存故障(不自动恢复, 复位或人工排障解除)
 * 注意     ： 可在任意任务上下文调用(含钩子); 首次锁存后不覆盖
 **************************************/
void app_vehicle_set_fault(FaultCode_t fault)
{
    if ( g_fault == FAULT_NONE )
    {
        g_fault = fault;
    }
    g_state = VEHICLE_FAULT;
}
