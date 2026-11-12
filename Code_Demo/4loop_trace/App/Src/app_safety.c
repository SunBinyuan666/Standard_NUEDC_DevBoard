/*****************************************************************************
 * @file      app_safety.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     安全队列与电机安全任务实现
 *
 * @note      队列契约(§6.2):
 *           sensor_queue: 生产=传感器任务 消费=控制任务 长=1 覆盖语义
 *           motor_cmd_queue: 生产=控制任务 消费=电机任务 长=1 覆盖语义
 *           "长度1+满时新值覆盖旧值"由 CMSIS-RTOS2 语义近似:
 *           put 前先非阻塞 get 清空, 保证消费者拿到的总是最新帧,
 *           历史帧永不排队消费。
 *
 *           电机任务安全链(§5.4 第6/7/8条):
 *           ①命令超30ms无新命令 → 自动停车
 *           ②FAULT 状态 → 停车且 STBY 拉低
 *           ③只有 RUNNING+命令新鲜+无锁存故障 → STBY 才允许高
 * @history   V1.0.0 首版                                            ---2026-11-12
 ******************************************************************************/
#include <stddef.h>
#include <string.h>
#include "cmsis_os2.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "app_config.h"
#include "app_safety.h"
#include "app_vehicle.h"
#include "bsp_motor.h"
#include "app_log.h"

/*==========================================================================
 *  静态队列资源
 *========================================================================*/
static osMessageQueueId_t g_sensor_queue;
static uint8_t  g_sensor_pool[sizeof(TraceSample_t)];
static StaticQueue_t g_sensor_cb;          /* 队列控制块(必须与 mq_mem 成对) */
static osMessageQueueAttr_t g_sensor_attr;

static osMessageQueueId_t g_cmd_queue;
static uint8_t  g_cmd_pool[sizeof(MotorCmd_t)];
static StaticQueue_t g_cmd_cb;
static osMessageQueueAttr_t g_cmd_attr;

/*==========================================================================
 *  任务栈与控制块(静态创建)
 *========================================================================*/
static uint64_t g_motor_stack[256];    /* 2KB(CMSIS栈单位=字节, 256*8) */
static StaticTask_t g_motor_tcb;       /* 任务控制块(必须与 stack_mem 成对) */
static osThreadAttr_t g_motor_attr;

/*************************************
 * 函数名称 ： queue_overwrite_put
 * 描述     ： 长度1队列的覆盖写入(先清后放)
 **************************************/
static void queue_overwrite_put(osMessageQueueId_t q, const void *data)
{
    uint8_t dummy[24];   /* 大于任一队列元素(TraceSample/MotorCmd 均<24B) */

    /* 非阻塞清空旧帧(最多一条), 再放新帧 → 语义=latest-value */
    while ( osMessageQueueGet(q, dummy, NULL, 0U ) == osOK )
    {
    }
    (void)osMessageQueuePut(q, data, 0U, 0U);
}

/*************************************
 * 函数名称 ： app_safety_init
 * 描述     ： 创建两条安全队列
 **************************************/
uint8_t app_safety_init(void)
{
    memset(&g_sensor_attr, 0, sizeof(g_sensor_attr));
    g_sensor_attr.name = "sensor_q";
    g_sensor_attr.cb_mem = &g_sensor_cb;
    g_sensor_attr.cb_size = sizeof(g_sensor_cb);
    g_sensor_attr.mq_mem = g_sensor_pool;
    g_sensor_attr.mq_size = sizeof(g_sensor_pool);
    g_sensor_queue = osMessageQueueNew(1U, sizeof(TraceSample_t),
                                       &g_sensor_attr);

    memset(&g_cmd_attr, 0, sizeof(g_cmd_attr));
    g_cmd_attr.name = "cmd_q";
    g_cmd_attr.cb_mem = &g_cmd_cb;
    g_cmd_attr.cb_size = sizeof(g_cmd_cb);
    g_cmd_attr.mq_mem = g_cmd_pool;
    g_cmd_attr.mq_size = sizeof(g_cmd_pool);
    g_cmd_queue = osMessageQueueNew(1U, sizeof(MotorCmd_t), &g_cmd_attr);

    return ( ( g_sensor_queue != NULL ) && ( g_cmd_queue != NULL ) ) ? 1U : 0U;
}

/*************************************
 * 函数名称 ： app_safety_sensor_push
 **************************************/
void app_safety_sensor_push(const TraceSample_t *sample)
{
    if ( g_sensor_queue != NULL )
    {
        queue_overwrite_put(g_sensor_queue, sample);
    }
}

/*************************************
 * 函数名称 ： app_safety_sensor_pop
 **************************************/
uint8_t app_safety_sensor_pop(TraceSample_t *sample)
{
    if ( ( g_sensor_queue == NULL ) || ( sample == NULL ) )
    {
        return 0U;
    }
    return ( osMessageQueueGet(g_sensor_queue, sample, NULL, 0U ) == osOK )
           ? 1U : 0U;
}

/*************************************
 * 函数名称 ： app_safety_cmd_push
 **************************************/
void app_safety_cmd_push(const MotorCmd_t *cmd)
{
    if ( g_cmd_queue != NULL )
    {
        queue_overwrite_put(g_cmd_queue, cmd);
    }
}

/*************************************
 * 函数名称 ： app_safety_cmd_pop
 **************************************/
uint8_t app_safety_cmd_pop(MotorCmd_t *cmd)
{
    if ( ( g_cmd_queue == NULL ) || ( cmd == NULL ) )
    {
        return 0U;
    }
    if ( osMessageQueueGet(g_cmd_queue, cmd, NULL, 0U ) != osOK )
    {
        return 0U;
    }
    /* 命令时间戳超时检查(§5.4 第7条): >30ms 视为命令流断流 */
    if ( ( osKernelGetTickCount() - cmd->timestamp ) > MOTOR_CMD_TIMEOUT_MS )
    {
        return 0U;
    }
    return 1U;
}

/*************************************
 * 函数名称 ： app_safety_motor_task
 * 描述     ： 电机安全任务主循环(5ms)
 * 注意     ： 不等日志/不阻塞UART; 换向保护在 bsp_motor_set 内部。
 *            STBY 使能条件(§5.4 第6条): RUNNING+命令新鲜+无故障。
 *            命令断流第一次仅停车不锁故障(可恢复), 由状态机
 *            决定是否升级(RUNNING 状态下断流本身就是异常, 记日志)
 **************************************/
void app_safety_motor_task(void *argument)
{
    MotorCmd_t cmd;
    uint8_t  have_cmd;
    uint32_t g_motor_log_div = 0U;   /* 心跳日志分频计数 */
    uint8_t  i;
    VehicleState_t state;
    LogMsg_t log_msg;

    (void)argument;
    (void)bsp_motor_init();

    for ( ; ; )
    {
        have_cmd = app_safety_cmd_pop(&cmd);
        state = app_vehicle_get_state();

        /* 故障/非RUNNING: 全零输出 + STBY 低(第二道关断) */
        if ( ( state != VEHICLE_RUNNING ) ||
         ( app_vehicle_get_fault() != FAULT_NONE ) )
        {
            (void)bsp_motor_set(MOTOR_ID_LF, 0);
            (void)bsp_motor_set(MOTOR_ID_LR, 0);
            (void)bsp_motor_set(MOTOR_ID_RF, 0);
            (void)bsp_motor_set(MOTOR_ID_RR, 0);
            bsp_motor_set_stby(0U);
        }
        else if ( have_cmd == 0U )
        {
            /* RUNNING 但命令断流>30ms: 自动停车(不锁存, 记日志) */
            (void)bsp_motor_set(MOTOR_ID_LF, 0);
            (void)bsp_motor_set(MOTOR_ID_LR, 0);
            (void)bsp_motor_set(MOTOR_ID_RF, 0);
            (void)bsp_motor_set(MOTOR_ID_RR, 0);
            bsp_motor_set_stby(0U);
        }
        else
        {
            /* 正常输出: 四路独立执行(架空测试可单独驱动一轮) */
            for ( i = 0U; i < ( uint8_t )MOTOR_ID_COUNT; i++ )
            {
                (void)bsp_motor_set(( MotorId_t )i, cmd.duty_permille[i]);
            }
            bsp_motor_set_stby(1U);
        }

        /* 心跳日志(非阻塞投递, 100ms 一次与日志任务节拍匹配, 减少丢弃) */
        g_motor_log_div++;
        if ( ( g_motor_log_div % ( LOG_TASK_PERIOD_MS / MOTOR_SAFETY_PERIOD_MS ) ) != 0U )
        {
            osDelayUntil( osKernelGetTickCount() + MOTOR_SAFETY_PERIOD_MS );
            continue;
        }
        log_msg.state = state;
        log_msg.left_duty =
            ( have_cmd != 0U ) ? cmd.duty_permille[MOTOR_ID_LF] : 0;
        log_msg.right_duty =
            ( have_cmd != 0U ) ? cmd.duty_permille[MOTOR_ID_RF] : 0;
        log_msg.fault = app_vehicle_get_fault();
        log_msg.tick = osKernelGetTickCount();
        app_log_submit(&log_msg);

        /* 绝对周期延迟(§6.3): 防执行时间累积造成周期漂移 */
        osDelayUntil( osKernelGetTickCount() + MOTOR_SAFETY_PERIOD_MS );
    }
}

/*************************************
 * 函数名称 ： app_safety_motor_task_create
 * 描述     ： 静态创建电机安全任务
 * 输入     ： 无
 * 输出     ： 无
 * 返回     ： 1 成功
 **************************************/
uint8_t app_safety_motor_task_create(void)
{
    memset(&g_motor_attr, 0, sizeof(g_motor_attr));
    g_motor_attr.name = "motor_safety";
    g_motor_attr.priority = osPriorityRealtime;     /* 最高业务优先级 */
    g_motor_attr.cb_mem = &g_motor_tcb;
    g_motor_attr.cb_size = sizeof(g_motor_tcb);
    g_motor_attr.stack_mem = g_motor_stack;
    g_motor_attr.stack_size = sizeof(g_motor_stack);
    return ( osThreadNew(app_safety_motor_task, NULL, &g_motor_attr ) != NULL )
           ? 1U : 0U;
}
