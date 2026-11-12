/***********************************************************************************
 * @file      tim.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     TIM2(HAL时基)/TIM3(四路电机PWM) 初始化接口
 *
 * @history   V1.0.0 首版                                            ---2026-11-12
 **********************************************************************************/
#ifndef __TIM_H__
#define __TIM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;

void MX_TIM2_Init(void);
void MX_TIM3_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __TIM_H__ */
