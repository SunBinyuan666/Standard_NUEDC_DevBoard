/*****************************************************************************
 * @file      bsp_key.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     板载按键 SW2/SW3/SW4 采样接口（低有效, 内部上拉）
 *
 * @hardware  SW2=PE13(启动) SW3=PE14(停止) SW4=PE15(参数模式预留);
 *           按下接地=低电平, 内部上拉
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#ifndef BSP_KEY_H
#define BSP_KEY_H

#include <stdint.h>

/* 按键编号(与物理丝印一致) */
#define KEY_ID_SW2     0U   /* 启动/继续 */
#define KEY_ID_SW3     1U   /* 停止 */
#define KEY_ID_SW4     2U   /* 参数模式预留, 首版不用 */
#define KEY_ID_COUNT   3U

/*************************************
 * 函数名称 ： bsp_key_read_raw
 * 描述     ： 读单个按键当前原始电平(不含消抖)
 * 输入     ： key_id - KEY_ID_SW2~KEY_ID_SW4
 * 输出     ： 无
 * 返回     ： 1=按下(低电平), 0=松开(高电平); key_id 非法返回 0
 * 注意     ： 仅返回瞬时电平, 消抖/沿检测由 ui_task 状态机完成
 **************************************/
uint8_t bsp_key_read_raw(uint8_t key_id);

#endif /* BSP_KEY_H */
