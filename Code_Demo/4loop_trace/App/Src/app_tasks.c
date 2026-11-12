/*****************************************************************************
 * @file      app_tasks.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     传感器采样/循迹控制/UI(按键LED) 任务实现与统一创建
 *
 * @note      优先级设计(§6.1 相对关系, CMSIS 数值越大越高):
 *           motor_safety(osPriorityRealtime) > sensor(osPriorityHigh)
 *           > control(osPriorityAboveNormal) > ui(osPriorityNormal)
 *           > log(osPriorityLow) —— 不给任务随意分相同最高优先级。
 *
 *           周期任务统一用 osDelayUntil 绝对周期(§6.3),
 *           执行时间不会累积漂移; 所有等待有界。
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#include <stddef.h>
#include <string.h>
#include "cmsis_os2.h"
#include "FreeRTOS.h"
#include "task.h"
#include "app_config.h"
#include "app_types.h"
#include "app_tasks.h"
#include "app_safety.h"
#include "app_vehicle.h"
#include "app_trace_control.h"
#include "app_log.h"
#include "bsp_trace_sensor.h"
#include "bsp_key.h"
#include "bsp_status_led.h"

/*==========================================================================
 *  事件组: 启动/停止/丢线/全黑/故障(停止与故障锁存至状态机处理)
 *========================================================================*/
static osEventFlagsId_t g_events;

/*==========================================================================
 *  静态任务资源(栈/属性, 全部静态创建)
 *========================================================================*/
static uint64_t g_sensor_stack[128];    /* 1KB */
static uint64_t g_ctrl_stack[192];      /* 1.5KB */
static uint64_t g_ui_stack[128];        /* 1KB */
static uint64_t g_log_stack[256];       /* 2KB: snprintf+UART 栈耗大 */

/* 任务控制块: cmsis_os2 要求 cb_mem 与 stack_mem 成对, 否则静默返回NULL */
static StaticTask_t g_sensor_tcb;
static StaticTask_t g_ctrl_tcb;
static StaticTask_t g_ui_tcb;
static StaticTask_t g_log_tcb;

static osThreadAttr_t g_sensor_attr;
static osThreadAttr_t g_ctrl_attr;
static osThreadAttr_t g_ui_attr;
static osThreadAttr_t g_log_attr;

/*************************************
 * 函数名称 ： trace_sensor_task
 * 描述     ： 2ms 采样四路探头→3次一致滤波→发布最新帧
 * 输入     ： argument - 未用
 **************************************/
static void trace_sensor_task(void *argument)
{
    TraceSample_t sample;
    uint8_t raw;

    (void)argument;
    for ( ; ; )
    {
        raw = bsp_trace_read_raw();
        (void)app_trace_filter_update(raw, &sample);
        app_safety_sensor_push(&sample);   /* 覆盖语义, 只留最新 */

        osDelayUntil( osKernelGetTickCount() + TRACE_SENSOR_PERIOD_MS );
    }
}

/*************************************
 * 函数名称 ： trace_control_task
 * 描述     ： 10ms 状态机+线位置PD+命令发布
 * 输入     ： argument - 未用
 **************************************/
static void trace_control_task(void *argument)
{
    TraceSample_t sample;
    MotorCmd_t cmd;
    uint32_t events;
    uint8_t  have_sample;
    uint32_t lost_start = 0U;
    uint32_t black_start = 0U;
    uint8_t  lost_timing = 0U;
    uint8_t  black_timing = 0U;
    uint32_t now;

    (void)argument;

    /* BOOT_SAFE 自检通过 → IDLE(§5.5: 外设与RTOS对象检查) */
    if ( ( app_vehicle_get_fault() == FAULT_NONE ) )
    {
        app_vehicle_set_state(VEHICLE_IDLE);
    }

    for ( ; ; )
    {
        now = osKernelGetTickCount();
        events = osEventFlagsGet(g_events);

        /* 停止事件优先于启动(§5.6 第5条), FAULT 锁存不可越权解除 */
        if ( ( events & VEH_EVT_STOP ) != 0U )
        {
            osEventFlagsClear(g_events, VEH_EVT_STOP | VEH_EVT_START);
            if ( app_vehicle_get_state() != VEHICLE_FAULT )
            {
                app_vehicle_set_state(VEHICLE_IDLE);
            }
        }
        else if ( ( events & VEH_EVT_START ) != 0U )
        {
            osEventFlagsClear(g_events, VEH_EVT_START);
            /* 启动条件(§5.5): 非FAULT+传感器新鲜+有探头压线+不全黑 */
            have_sample = app_safety_sensor_pop(&sample);
            if ( ( app_vehicle_get_state() == VEHICLE_IDLE ) &&
                 ( have_sample != 0U ) &&
                 ( ( now - sample.sample_tick ) <= SENSOR_DATA_STALE_MS ) &&
                 ( sample.mask != 0x00U ) && ( sample.mask != 0x0FU ) )
            {
                app_vehicle_set_state(VEHICLE_RUNNING);
            }
        }
        else
        {
            /* 无启停事件时仍需最新帧做循迹与超时判定 */
            have_sample = app_safety_sensor_pop(&sample);
        }

        /* 丢线/全黑计时(仅RUNNING有意义) */
        if ( app_vehicle_get_state() == VEHICLE_RUNNING )
        {
            if ( have_sample != 0U )
            {
                /* 传感器新鲜度: >20ms 未更新禁止继续 RUNNING(§6.3) */
                if ( ( now - sample.sample_tick ) > SENSOR_DATA_STALE_MS )
                {
                    app_vehicle_set_fault(FAULT_SENSOR_STALE);
                }

                if ( sample.is_line_lost != 0U )
                {
                    if ( lost_timing == 0U )
                    {
                        lost_timing = 1U; lost_start = now;
                    }
                    else if ( ( now - lost_start ) >= LINE_LOST_STOP_MS )
                    {
                        /* 50ms 全白 → 停车进 LINE_LOST(按键恢复) */
                        osEventFlagsSet(g_events, VEH_EVT_LOST);
                        app_vehicle_set_state(VEHICLE_LINE_LOST);
                        lost_timing = 0U;
                    }
                }
                else
                {
                    lost_timing = 0U;
                }

                if ( sample.is_all_black != 0U )
                {
                    if ( black_timing == 0U )
                    {
                        black_timing = 1U; black_start = now;
                    }
                    else if ( ( now - black_start ) >= ALL_BLACK_STOP_MS )
                    {
                        /* 500ms 全黑 → 停车等人工(§5.6 第3条) */
                        osEventFlagsSet(g_events, VEH_EVT_ALLBLK);
                        app_vehicle_set_state(VEHICLE_LINE_LOST);
                        black_timing = 0U;
                    }
                }
                else
                {
                    black_timing = 0U;
                }
            }
        }
        else
        {
            lost_timing = 0U;
            black_timing = 0U;
        }

        /* 线位置PD一步(内部含丢线30ms补偿/全黑直行/非RUNNING清零) */
        if ( have_sample == 0U )
        {
            /* 无帧防御: 构造丢线帧让控制器输出安全零 */
            memset(&sample, 0, sizeof(sample));
            sample.is_line_lost = 1U;
            sample.is_valid = 0U;
        }
        app_trace_control_step(&sample, app_vehicle_get_state(), &cmd);
        app_safety_cmd_push(&cmd);

        osDelayUntil( now + TRACE_CONTROL_PERIOD_MS );
    }
}

/*************************************
 * 函数名称 ： ui_task
 * 描述     ： 20ms 按键消抖(3次一致/沿触发)+LED状态显示
 * 输入     ： argument - 未用
 **************************************/
static void ui_task(void *argument)
{
    uint8_t press_cnt[KEY_ID_COUNT] = { 0U, 0U, 0U };
    uint8_t release_cnt[KEY_ID_COUNT] = { 0U, 0U, 0U };
    uint8_t locked[KEY_ID_COUNT] = { 0U, 0U, 0U };
    uint8_t k;
    uint8_t level;
    uint32_t led_cnt = 0U;
    VehicleState_t state;

    (void)argument;
    for ( ; ; )
    {
        /* 按键扫描: 连续3次有效电平确认按下, 按住不重触发(§5.6 第4条) */
        for ( k = 0U; k < ( uint8_t )KEY_ID_COUNT; k++ )
        {
            level = bsp_key_read_raw(k);
            if ( level != 0U )
            {
                press_cnt[k]++;
                release_cnt[k] = 0U;
                if ( ( press_cnt[k] >= KEY_DEBOUNCE_SAMPLES ) &&
                     ( locked[k] == 0U ) )
                {
                    locked[k] = 1U;
                    if ( k == KEY_ID_SW2 )
                    {
                        osEventFlagsSet(g_events, VEH_EVT_START);
                    }
                    else if ( k == KEY_ID_SW3 )
                    {
                        osEventFlagsSet(g_events, VEH_EVT_STOP);
                    }
                    /* SW4 预留不触发 */
                }
            }
            else
            {
                release_cnt[k]++;
                press_cnt[k] = 0U;
                if ( release_cnt[k] >= KEY_DEBOUNCE_SAMPLES )
                {
                    locked[k] = 0U;   /* 松开确认才解锁(单事件) */
                }
            }
        }

        /* LED 显示(§3.5): LED3 运行慢闪, LED4 丢线常亮, LED5 故障快闪 */
        state = app_vehicle_get_state();
        led_cnt++;
        bsp_led_write(STATUS_LED_ID_LED4,
                      ( state == VEHICLE_LINE_LOST ) ? 1U : 0U);
        if ( state == VEHICLE_FAULT )
        {
            /* 快闪: 20ms*10=200ms 翻转 */
            if ( ( led_cnt % 10U ) == 0U )
            {
                bsp_led_toggle(STATUS_LED_ID_LED5);
            }
        }
        else
        {
            bsp_led_write(STATUS_LED_ID_LED5, 0U);
            if ( state == VEHICLE_RUNNING )
            {
                /* 慢闪: 20ms*50=1s 翻转 */
                if ( ( led_cnt % 50U ) == 0U )
                {
                    bsp_led_toggle(STATUS_LED_ID_LED3);
                }
            }
            else
            {
                bsp_led_write(STATUS_LED_ID_LED3, 0U);   /* 停止熄灭 */
            }
        }

        osDelayUntil( osKernelGetTickCount() + UI_TASK_PERIOD_MS );
    }
}

/*************************************
 * 函数名称 ： app_tasks_create_all
 * 描述     ： 创建事件组与四个任务(电机任务在 app_safety)
 **************************************/
uint8_t app_tasks_create_all(void)
{
    osThreadId_t tid;

    g_events = osEventFlagsNew(NULL);
    if ( g_events == NULL )
    {
        return 0U;
    }

    memset(&g_sensor_attr, 0, sizeof(g_sensor_attr));
    g_sensor_attr.name = "trace_sensor";
    g_sensor_attr.priority = osPriorityHigh;
    g_sensor_attr.cb_mem = &g_sensor_tcb;
    g_sensor_attr.cb_size = sizeof(g_sensor_tcb);
    g_sensor_attr.stack_mem = g_sensor_stack;
    g_sensor_attr.stack_size = sizeof(g_sensor_stack);
    tid = osThreadNew(trace_sensor_task, NULL, &g_sensor_attr);
    if ( tid == NULL ) { return 0U; }

    memset(&g_ctrl_attr, 0, sizeof(g_ctrl_attr));
    g_ctrl_attr.name = "trace_ctrl";
    g_ctrl_attr.priority = osPriorityAboveNormal;
    g_ctrl_attr.cb_mem = &g_ctrl_tcb;
    g_ctrl_attr.cb_size = sizeof(g_ctrl_tcb);
    g_ctrl_attr.stack_mem = g_ctrl_stack;
    g_ctrl_attr.stack_size = sizeof(g_ctrl_stack);
    tid = osThreadNew(trace_control_task, NULL, &g_ctrl_attr);
    if ( tid == NULL ) { return 0U; }

    memset(&g_ui_attr, 0, sizeof(g_ui_attr));
    g_ui_attr.name = "ui";
    g_ui_attr.priority = osPriorityNormal;
    g_ui_attr.cb_mem = &g_ui_tcb;
    g_ui_attr.cb_size = sizeof(g_ui_tcb);
    g_ui_attr.stack_mem = g_ui_stack;
    g_ui_attr.stack_size = sizeof(g_ui_stack);
    tid = osThreadNew(ui_task, NULL, &g_ui_attr);
    if ( tid == NULL ) { return 0U; }

    memset(&g_log_attr, 0, sizeof(g_log_attr));
    g_log_attr.name = "status_log";
    g_log_attr.priority = osPriorityLow;
    g_log_attr.cb_mem = &g_log_tcb;
    g_log_attr.cb_size = sizeof(g_log_tcb);
    g_log_attr.stack_mem = g_log_stack;
    g_log_attr.stack_size = sizeof(g_log_stack);
    tid = osThreadNew(app_log_task, NULL, &g_log_attr);
    if ( tid == NULL ) { return 0U; }

    return 1U;
}
