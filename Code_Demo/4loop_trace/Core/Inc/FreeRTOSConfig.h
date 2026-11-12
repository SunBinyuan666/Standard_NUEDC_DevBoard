/*****************************************************************************
 * @file      FreeRTOSConfig.h
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.1
 * @date      2026-11-12
 * @brief     FreeRTOS 内核配置（F103VET6 / Cortex-M3 / 72MHz / 1kHz 节拍）
 *           按《小车循迹工程详细设计要求》§4.3：CMSIS-RTOS2、1tick=1ms、
 *           栈溢出检查 2 级、malloc 失败钩子开启。
 *
 * @note      CMSIS-RTOS2 包装层(cmsis_os2.c)对内核配置有硬性要求:
 *           configMAX_PRIORITIES=56(必须)、TIMERS=1、TRACE_FACILITY=1、
 *           一组 INCLUDE_*=1、CMSIS_device_header 宏 —— 已全部满足。
 *           任务本体仍按设计要求全部静态创建(业务代码不动态建删)。
 * @history   V1.0.1 修 CMSIS-RTOS2 包装层硬性配置要求       ---2026-11-12
 *            V1.0.0 首版: 手工配置（骨架未集成CubeMX FreeRTOS生成器） ---2026-11-12
 ******************************************************************************/
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/*-----------------------------------------------------------
 * 应用层包含
 *----------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* cmsis_os2.c 需要: 设备头通过宏引入 */
#define CMSIS_device_header                    "stm32f1xx.h"

/* 中断优先级分组 4：全部 4 位都是抢占优先级，符合设计要求 §4.1 */
#define configPRIO_BITS                         4U

/*-----------------------------------------------------------
 * 基础内核配置
 *----------------------------------------------------------*/
#define configUSE_PREEMPTION                    1U
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0U   /* CM3 无 CLZ 指令, 必须为 0 */
#define configUSE_TICKLESS_IDLE                 0U
#define configUSE_IDLE_HOOK                     0U
#define configUSE_TICK_HOOK                     0U
#define configCPU_CLOCK_HZ                      ( SystemCoreClock )
#define configTICK_RATE_HZ                      ( ( TickType_t ) 1000U )
#define configMAX_PRIORITIES                    ( 56U )  /* cmsis_os2 硬性要求 */
#define configMINIMAL_STACK_SIZE                ( ( uint16_t ) 128U )
#define configTOTAL_HEAP_SIZE                   ( ( size_t ) 16384U )
#define configMAX_TASK_NAME_LEN                 ( 16U )
#define configUSE_16_BIT_TICKS                  0U
#define configIDLE_SHOULD_YIELD                 1U
#define configUSE_TASK_NOTIFICATIONS            1U
#define configTASK_NOTIFICATION_ARRAY_ENTRIES   1U
#define configUSE_MUTEXES                       1U
#define configUSE_RECURSIVE_MUTEXES             1U
#define configUSE_COUNTING_SEMAPHORES           1U
#define configQUEUE_REGISTRY_SIZE               0U
#define configUSE_QUEUE_SETS                    0U
#define configUSE_TIME_SLICING                  1U
#define configUSE_NEWLIB_REENTRANT              0U
#define configENABLE_BACKWARD_COMPATIBILITY     0U
#define configNUM_THREAD_LOCAL_STORAGE_POINTERS 0U
#define configUSE_TRACE_FACILITY                1U   /* cmsis_os2 枚举线程要求 */
#define configUSE_STATS_FORMATTING_FUNCTIONS    0U
#define configGENERATE_RUN_TIME_STATS           0U

/* 静态创建支持 + 动态保留(cmsis_os2 内部实现要用, 业务任务仍全静态) */
#define configSUPPORT_STATIC_ALLOCATION         1U
#define configSUPPORT_DYNAMIC_ALLOCATION        1U

/*-----------------------------------------------------------
 * 内存申请钩子与栈溢出检查（调试版本诊断, 设计要求 §4.3）
 *----------------------------------------------------------*/
#define configCHECK_FOR_STACK_OVERFLOW          2U
#define configUSE_MALLOC_FAILED_HOOK            1U

/*-----------------------------------------------------------
 * 软件定时器(cmsis_os2 要求开启; 业务代码不使用)
 *----------------------------------------------------------*/
#define configUSE_TIMERS                        1U
#define configTIMER_TASK_PRIORITY               ( 2U )
#define configTIMER_QUEUE_LENGTH                4U
#define configTIMER_TASK_STACK_DEPTH            256U

/*-----------------------------------------------------------
 * 可选函数（按 cmsis_os2 硬性要求全开）
 *----------------------------------------------------------*/
#define INCLUDE_vTaskPrioritySet                1U
#define INCLUDE_uxTaskPriorityGet               1U
#define INCLUDE_vTaskDelete                     1U
#define INCLUDE_vTaskSuspend                    1U
#define INCLUDE_vTaskDelayUntil                 1U
#define INCLUDE_vTaskDelay                      1U
#define INCLUDE_xTaskGetSchedulerState          1U
#define INCLUDE_xTaskGetCurrentTaskHandle       1U
#define INCLUDE_uxTaskGetStackHighWaterMark     1U
#define INCLUDE_uxTaskGetStackHighWaterMark2    1U
#define INCLUDE_eTaskGetState                   1U
#define INCLUDE_xTaskGetIdleTaskHandle          1U
#define INCLUDE_xTaskAbortDelay                 1U
#define INCLUDE_xTaskGetHandle                  1U
#define INCLUDE_xTaskResumeFromISR              1U
#define INCLUDE_xTimerPendFunctionCall          1U
#define INCLUDE_xSemaphoreGetMutexHolder        1U

/*-----------------------------------------------------------
 * 中断优先级模型（Cortex-M3, 分组4）
 * 优先级 >= configMAX_SYSCALL_INTERRUPT_PRIORITY(5<<4=80) 的 ISR
 * 才允许调用 FromISR API；更高优先级（数值更小）中断禁止调用。
 * 本工程业务 ISR 仅 TIM2(HAL时基,优先级0,不调RTOS API)，
 * 无传感器/串口中断（设计要求 §4.1 第6条）。
 *----------------------------------------------------------*/
#define configKERNEL_INTERRUPT_PRIORITY         ( 15U << 4U )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    ( 5U  << 4U )

/*-----------------------------------------------------------
 * 向量名映射(CubeMX 标准): port.c 的裸函数实现直接顶替向量表符号,
 * 禁止在 it.c 用包装函数转发 —— 会破坏上下文切换的栈帧协议
 *----------------------------------------------------------*/
#define vPortSVCHandler    SVC_Handler
#define xPortPendSVHandler PendSV_Handler

#endif /* FREERTOS_CONFIG_H */
