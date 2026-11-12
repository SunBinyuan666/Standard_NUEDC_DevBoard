/*******************************************************************************
 * @file      tim.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.1.0
 * @date      2026-11-13
 * @brief     TIM3四路电机PWM初始化接口
 *
 * @history   V1.1.0 删除TIM2接口                              ---2026-11-13
 *            V1.0.0 首版: TIM2/TIM3接口                       ---2026-11-12
 ******************************************************************************/
#ifndef __TIM_H__
#define __TIM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern TIM_HandleTypeDef htim3;

void MX_TIM3_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __TIM_H__ */
