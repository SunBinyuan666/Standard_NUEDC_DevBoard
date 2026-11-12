/*****************************************************************************
 * @file      bsp_motor.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.1.0
 * @date      2026-11-13
 * @brief     两块 TB6612FNG 四路电机方向/PWM/安全使能驱动接口
 *           本模块是唯一允许直接写 PWM/方向脚/STBY 的模块
 *
 * @hardware  STM32F103VET6; TIM3 CH1~CH4=PA6/PA7/PB0/PB1 (20kHz);
 *           方向脚 PE2~PE5(驱动板1)/PE7~PE10(驱动板2);
 *           STBY=PE11(板1)/PE12(板2), 高电平使能; 3.3V逻辑
 * @history   V1.1.0 测试版: PWM启动增加失败关断与错误返回   ---2026-11-13
 *            V1.0.0 首版: 四路独立输出+换向保护+故障关闭    ---2026-11-12
 ******************************************************************************/
#ifndef BSP_MOTOR_H
#define BSP_MOTOR_H

#include "app_types.h"

/*************************************
 * 函数名称 ： bsp_motor_init
 * 描述     ： 初始化四路PWM/方向脚/STBY, 全部输出0, STBY拉低待机
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： MOTOR_OK成功 / MOTOR_ERR_NOT_READY任一PWM启动失败
 * 注意     ： 仅初始化阶段调用; 调用前 STBY 必须已是低电平(硬件下拉)
 **************************************/
MotorErr_t bsp_motor_init(void);

/*************************************
 * 函数名称 ： bsp_motor_set
 * 描述     ： 设置单个电机有符号占空比(含极性映射/限幅/换向保护)
 * 输入     ： motor_id - 电机编号 MOTOR_ID_LF~MOTOR_ID_RR
 *            duty_permille - -1000~+1000, 正=该车定义的前进
 * 输出     ： 无
 * 返回     ： MOTOR_OK / MOTOR_ERR_PARAM
 * 注意     ： 仅允许 app_motor_test 调用(本测试唯一写者);
 *            反向切换时内部先清PWM再改方向脚再延时恢复
 **************************************/
MotorErr_t bsp_motor_set(MotorId_t motor_id, int16_t duty_permille);

/*************************************
 * 函数名称 ： bsp_motor_set_stby
 * 描述     ： 控制两块驱动板 STBY 总使能
 * 输入     ： enable - 1=使能输出, 0=待机(输出高阻)
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： 仅允许 app_motor_test 调用(本测试唯一写者);
 *            使能前置条件见测试步骤表, 拉低即硬关断
 **************************************/
void bsp_motor_set_stby(uint8_t enable);

/*************************************
 * 函数名称 ： bsp_motor_emergency_stop
 * 描述     ： 紧急停止: CCR1~4=0 且两个 STBY 拉低(设计要求 §5.4 第5条)
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： 可在 fault 钩子/中断上下文安全调用(纯寄存器操作,无RTOS API)
 **************************************/
void bsp_motor_emergency_stop(void);

#endif /* BSP_MOTOR_H */
