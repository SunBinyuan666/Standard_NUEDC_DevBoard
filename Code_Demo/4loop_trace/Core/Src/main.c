/* USER CODE BEGIN Header */
/* 注: 文件信息见顶部规范文件头 (个人编程代码规范) */
/* USER CODE END Header */
/*****************************************************************************
 * @file      main.c
 * @author    Sunbinyuan（EEE2409036@xmu.edu.my）
 * @version   V1.0.0
 * @date      2026-11-12
 * @brief     四轮小车循迹工程主入口(FreeRTOS/CMSIS-RTOS2)
 *           只负责初始化、创建 RTOS 对象和启动调度器(§5.1 分层),
 *           业务逻辑全部在 App/BSP 层。
 *
 * @note      初始化链(安全顺序, §4.2):
 *           HAL_Init → 时钟(72MHz) → GPIO(STBY=0 先于 PWM) →
 *           TIM2(HAL时基) → TIM3 PWM(CCR=0) → USART1 →
 *           osKernelInitialize → 队列/任务创建(静态) → osKernelStart。
 *           CMSIS-RTOS2 铁律: osKernelInitialize 必须先于任何对象创建。
 *           调度器启动失败路径: 电机本就未使能(STBY低+CCR0),
 *           绝不保持最后输出(§6.3)。
 *
 * @history   V1.0.0 首版: 按设计要求搭 FreeRTOS 循迹架构   ---2026-11-12
 ******************************************************************************/
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "gpio.h"
#include "tim.h"
#include "usart.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "cmsis_os2.h"
#include "app_config.h"
#include "app_types.h"
#include "app_safety.h"
#include "app_vehicle.h"
#include "app_log.h"
#include "app_tasks.h"
#include "bsp_motor.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();       /* STBY=0 方向脚=0 LED灭, 先于 PWM 使能(§4.2) */
  MX_TIM2_Init();       /* HAL 时基(SysTick 已让给 FreeRTOS) */
  MX_TIM3_Init();       /* 四路 PWM, CCR=0 */
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */

  /* HAL 时基切换: TIM2 1ms 中断驱动 HAL_GetTick(SysTick 归 RTOS) */
  (void)HAL_TIM_Base_Start_IT(&htim2);

  /* CMSIS-RTOS2: 内核初始化必须先于一切对象创建 */
  (void)osKernelInitialize();

  /* ---- RTOS 对象与任务创建(全部静态), 任一失败锁存 FAULT ---- */
  if ( app_safety_init() == 0U )                /* sensor/cmd 队列 */
  {
      app_vehicle_set_fault(FAULT_RTOS_OBJECT);
  }
  if ( app_log_init() == 0U )                   /* 日志队列 */
  {
      app_vehicle_set_fault(FAULT_RTOS_OBJECT);
  }
  if ( app_safety_motor_task_create() == 0U )   /* 电机安全任务(最高优先级) */
  {
      app_vehicle_set_fault(FAULT_RTOS_OBJECT);
  }
  if ( app_tasks_create_all() == 0U )           /* 传感器/控制/UI/日志任务 */
  {
      app_vehicle_set_fault(FAULT_RTOS_OBJECT);
  }

  /* 启动调度器, 不再返回; 上电默认 IDLE, 等待 SW2 明确启动(§1 第6条) */
  if ( osKernelGetState() == osKernelReady )
  {
      (void)osKernelStart();
  }

  /* 调度器启动失败兜底: 电机确保关闭后死循环(不保持任何输出) */
  bsp_motor_emergency_stop();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/*************************************
 * 函数名称 ： HAL_TIM_PeriodElapsedCallback
 * 描述     ： TIM2 1ms 周期中断回调 = HAL 时基(HAL_GetTick 数据源)
 *           (stm32f1xx_hal_tim.c __weak 的强符号覆盖, 禁止 static)
 * 输入     ： htim - 定时器句柄
 * 输出     ： 无
 * 返回     ： 无
 * 注意     ： CubeMX 的 TIM 时基模板同款逻辑; SysTick 已归 FreeRTOS
 **************************************/
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if ( htim->Instance == TIM2 )
  {
    HAL_IncTick();
  }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  /* 故障路径不等 RTOS: 直接寄存器关断电机(PWM=0+STBY低)再死循环(§6.3) */
  bsp_motor_emergency_stop();
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
