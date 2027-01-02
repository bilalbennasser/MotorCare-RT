/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "i2c.h"
#include "tim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include <stdint.h>
#include "ina219.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef struct
{
    uint32_t time_ms;
    uint32_t dt_ms;
    int32_t delta;
    float rpm;
    uint8_t duty_percent;

    INA219_Measurements_t electrical;
    HAL_StatusTypeDef electrical_status;

} RpmSample_t;


typedef enum
{
    MOTOR_FAULT_NONE = 0,
    MOTOR_FAULT_SENSOR,
    MOTOR_FAULT_OVERCURRENT
} MotorFaultReason_t;



/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

#define ENCODER_COUNTS_PER_REV 813.4f
#define RPM_SAMPLE_PERIOD_MS 100U
#define RPM_LOG_CAPACITY 32U

#define INA219_FAULT_INJECTION_TEST 0U
#define I2C_RECOVERY_TEST 0U

#define MOTOR_OVERCURRENT_BOOST_A 0.40f
#define MOTOR_OVERCURRENT_RUN_A 0.10f
#define MOTOR_OVERCURRENT_CONFIRM_SAMPLES 2U

#define MOTOR_OVERCURRENT_TEST 0U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/

/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

volatile float motor_rpm = 0.0f;
volatile int32_t encoder_delta = 0;
volatile uint32_t rpm_dt_ms = 0;

volatile RpmSample_t rpm_log[RPM_LOG_CAPACITY];
volatile uint32_t rpm_log_count = 0;

volatile HAL_StatusTypeDef ina219_status = HAL_BUSY;
volatile uint32_t ina219_i2c_error = 0;

volatile uint16_t ina219_config = 0;
volatile HAL_StatusTypeDef ina219_read_status = HAL_BUSY;

volatile HAL_StatusTypeDef ina219_init_status = HAL_BUSY;

volatile HAL_StatusTypeDef ina219_cal_read_status = HAL_BUSY;

volatile uint16_t ina219_calibration = 0;

volatile INA219_Measurements_t ina219_measurements;

volatile HAL_StatusTypeDef ina219_meas_status = HAL_BUSY;

volatile uint32_t ina219_sample_count = 0;
volatile uint32_t ina219_error_count = 0;

volatile uint8_t motor_fault_latched = 0;

volatile HAL_StatusTypeDef motor_fault_status = HAL_OK;

volatile uint32_t motor_fault_time_ms = 0;

volatile uint32_t ina219_consecutive_errors = 0;

volatile uint32_t i2c_recovery_attempts = 0;
volatile uint32_t i2c_recovery_successes = 0;

volatile uint32_t i2c_last_recovery_ms = 0;

volatile HAL_StatusTypeDef i2c_recovery_status = HAL_BUSY;

volatile uint8_t motor_rearm_required = 0;

volatile uint32_t i2c_test_attempts = 0;
volatile uint32_t i2c_test_last_error = 0;

volatile MotorFaultReason_t motor_fault_reason = MOTOR_FAULT_NONE;

volatile uint32_t motor_overcurrent_count = 0;

volatile float motor_current_limit_a = 0.0f;
volatile float motor_protection_current_a = 0.0f;
volatile float motor_fault_current_a = 0.0f;

volatile uint32_t motor_overcurrent_test_count = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


static HAL_StatusTypeDef INA219_Recover(void)
{
    HAL_StatusTypeDef status;
    uint16_t config = 0;
    uint16_t calibration = 0;
    INA219_Measurements_t sample = {0};

    // Recover STM32 I2C peripheral
    status = I2C1_RecoverPeripheral();

    if (status != HAL_OK)
        return status;

    // Invalidate previous configuration checks
    ina219_init_status = HAL_BUSY;
    ina219_read_status = HAL_BUSY;
    ina219_cal_read_status = HAL_BUSY;
    ina219_config = 0;
    ina219_calibration = 0;

    // Check sensor communication
    ina219_status = HAL_I2C_IsDeviceReady(
        &hi2c1, INA219_ADDR_7BIT << 1, 1, 10);

    ina219_i2c_error = HAL_I2C_GetError(&hi2c1);

    if (ina219_status != HAL_OK)
        return ina219_status;

    // Restore sensor configuration
    ina219_init_status = INA219_Init(&hi2c1);

    if (ina219_init_status != HAL_OK)
        return ina219_init_status;

    // Verify configuration
    ina219_read_status = INA219_ReadRegister(
        &hi2c1, INA219_REG_CONFIG, &config);

    if (ina219_read_status != HAL_OK)
        return ina219_read_status;

    ina219_config = config;

    // Verify calibration
    ina219_cal_read_status = INA219_ReadRegister(
        &hi2c1, INA219_REG_CALIBRATION,
        &calibration);

    if (ina219_cal_read_status != HAL_OK)
        return ina219_cal_read_status;

    ina219_calibration = calibration;

    if (config != INA219_CONFIG_VALUE ||
        calibration != INA219_CAL_VALUE)
    {
        return HAL_ERROR;
    }

    // Wait for new conversions, motor disabled
    HAL_Delay(100);

    status = INA219_ReadMeasurements(
        &hi2c1, &sample);

    if (status == HAL_OK)
    {
        ina219_measurements = sample;
    }

    return status;
}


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
  MX_GPIO_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */

  // Keep motor driver disabled
  HAL_GPIO_WritePin(MOTOR_STBY_GPIO_Port,
                    MOTOR_STBY_Pin,
                    GPIO_PIN_RESET);

  // Start PWM channel 1
  if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK)
  {
      Error_Handler();
  }

  // Start PWM channel 2
  if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2) != HAL_OK)
  {
      Error_Handler();
  }

  // CH1: 0% duty cycle
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);

  // CH2: 0% duty cycle
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0);

  // Reset encoder counter
  __HAL_TIM_SET_COUNTER(&htim2, 0);

  // Start quadrature encoder acquisition
  if (HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL) != HAL_OK)
  {
      Error_Handler();
  }


  // Check INA219 I2C communication
  ina219_status = HAL_I2C_IsDeviceReady(
      &hi2c1,
      INA219_ADDR_7BIT << 1,
      3,
      100
  );

  ina219_i2c_error = HAL_I2C_GetError(&hi2c1);


  uint16_t config_value = 0;
  uint16_t cal_value = 0;

  if (ina219_status == HAL_OK)
  {
      ina219_init_status = INA219_Init(&hi2c1);

      if (ina219_init_status == HAL_OK)
      {
          // Verify configuration register
          ina219_read_status = INA219_ReadRegister(
              &hi2c1,
              INA219_REG_CONFIG,
              &config_value);

          if (ina219_read_status == HAL_OK)
          {
              ina219_config = config_value;
          }

          // Verify calibration register
          ina219_cal_read_status = INA219_ReadRegister(
              &hi2c1,
              INA219_REG_CALIBRATION,
              &cal_value);

          if (ina219_cal_read_status == HAL_OK)
          {
              ina219_calibration = cal_value;
          }

          if (ina219_init_status == HAL_OK &&
              ina219_read_status == HAL_OK &&
              ina219_cal_read_status == HAL_OK &&
              ina219_config == INA219_CONFIG_VALUE &&
              ina219_calibration == INA219_CAL_VALUE)
          {
              INA219_Measurements_t sample = {0};

              HAL_Delay(100);

              ina219_meas_status = INA219_ReadMeasurements(
                  &hi2c1, &sample);



              if (ina219_meas_status == HAL_OK)
              {
                  ina219_measurements = sample;
              }
          }
      }
  }

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Initialize leds */
  BSP_LED_Init(LED2);

  /* Initialize USER push-button, will be used to trigger an interrupt each time it's pressed.*/
  BSP_PB_Init(BUTTON_USER, BUTTON_MODE_EXTI);

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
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


void MotorCare_Run(void)
{


	// Motor finite state machine
	  typedef enum
	  {
	      MOTOR_IDLE,
	      MOTOR_DEBOUNCE,
	      MOTOR_WAKEUP,
	      MOTOR_BOOST,
	      MOTOR_RUN,
	      MOTOR_DONE
	  } MotorState_t;

	  MotorState_t motor_state = MOTOR_IDLE;

	  uint32_t state_start_ms = 0;

	  // Read initial button state
	  GPIO_PinState button_idle =
	      HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13);

	  // Initialize RPM measurement
	  uint32_t rpm_last_count = __HAL_TIM_GET_COUNTER(&htim2);
	  uint32_t rpm_last_ms = HAL_GetTick();

	  while (1)
	  {




	    uint32_t now = HAL_GetTick();

	    // ==============================================
	    // PERIODIC RPM MEASUREMENT
	    // ==============================================

	    uint32_t elapsed_ms = now - rpm_last_ms;

	    if (elapsed_ms >= RPM_SAMPLE_PERIOD_MS)
	    {
	        uint32_t count_now = __HAL_TIM_GET_COUNTER(&htim2);

	        // Unsigned difference with 32-bit rollover
	        uint32_t raw_delta = count_now - rpm_last_count;

	        // Convert modular difference to signed counts
	        if (raw_delta <= INT32_MAX)
	        {
	            encoder_delta = (int32_t)raw_delta;
	        }
	        else
	        {
	            encoder_delta =
	                -1 - (int32_t)(UINT32_MAX - raw_delta);
	        }

	        // Actual sampling interval
	        rpm_dt_ms = elapsed_ms;

	        // Signed output shaft speed in RPM
	        motor_rpm = ((float)encoder_delta * 60000.0f) /
	                    (ENCODER_COUNTS_PER_REV *
	                     (float)elapsed_ms);



	        // Periodic electrical measurement
	        INA219_Measurements_t electrical_sample = {0};

	        ina219_meas_status = HAL_ERROR;

	        if (ina219_init_status == HAL_OK &&
	            ina219_read_status == HAL_OK &&
	            ina219_cal_read_status == HAL_OK &&
	            ina219_config == INA219_CONFIG_VALUE &&
	            ina219_calibration == INA219_CAL_VALUE)
	        {
	        #if I2C_RECOVERY_TEST
	            if (ina219_sample_count >= 20U &&
	                i2c_recovery_attempts == 0U &&
	                i2c_test_attempts < 3U)
	            {
	                uint8_t test_data[2] = {0};

	                i2c_test_attempts++;

	                ina219_meas_status = HAL_I2C_Mem_Read(
	                    &hi2c1,
	                    0x41U << 1,
	                    INA219_REG_CONFIG,
	                    I2C_MEMADD_SIZE_8BIT,
	                    test_data,
	                    2,
	                    5);

	                i2c_test_last_error =
	                    HAL_I2C_GetError(&hi2c1);

	                // Unexpected ACK: read the actual sensor
	                if (ina219_meas_status == HAL_OK)
	                {
	                    ina219_meas_status =
	                        INA219_ReadMeasurements(
	                            &hi2c1, &electrical_sample);
	                }
	            }
	            else
	        #endif
	            {
	                ina219_meas_status = INA219_ReadMeasurements(
	                    &hi2c1, &electrical_sample);
	            }
	        }

	        // Fault injection test
	        #if INA219_FAULT_INJECTION_TEST
	        if (motor_state == MOTOR_RUN &&
	            (now - state_start_ms) >= 500U)
	        {
	            ina219_meas_status = HAL_ERROR;

	            electrical_sample =
	                (INA219_Measurements_t){0};
	        }
	        #endif

	        if (ina219_meas_status == HAL_OK)
	        {
	            ina219_measurements = electrical_sample;
	            ina219_sample_count++;
	            ina219_consecutive_errors = 0;
	        }
	        else
	        {
	            ina219_error_count++;
	            ina219_consecutive_errors++;
	        }




	        // Overcurrent protection
	        if (motor_state == MOTOR_BOOST ||
	            motor_state == MOTOR_RUN)
	        {
	            if (ina219_meas_status == HAL_OK)
	            {
	                motor_current_limit_a =
	                    (motor_state == MOTOR_BOOST)
	                    ? MOTOR_OVERCURRENT_BOOST_A
	                    : MOTOR_OVERCURRENT_RUN_A;

	                // Absolute supply current
	                motor_protection_current_a =
	                    electrical_sample.current_a;

	                if (motor_protection_current_a < 0.0f)
	                {
	                    motor_protection_current_a =
	                        -motor_protection_current_a;
	                }

	        #if MOTOR_OVERCURRENT_TEST
	                if (motor_state == MOTOR_RUN &&
	                    (now - state_start_ms) >= 500U)
	                {
	                    // Simulated overcurrent for protection test
	                    motor_protection_current_a = 0.20f;
	                    motor_overcurrent_test_count++;
	                }
	        #endif

	                if (motor_protection_current_a >=
	                    motor_current_limit_a)
	                {
	                    if (motor_overcurrent_count <
	                        MOTOR_OVERCURRENT_CONFIRM_SAMPLES)
	                    {
	                        motor_overcurrent_count++;
	                    }
	                }
	                else
	                {
	                    motor_overcurrent_count = 0U;
	                }
	            }
	            else
	            {
	                motor_overcurrent_count = 0U;
	            }
	        }




	        // Record RPM during the motor test
	        if ((motor_state == MOTOR_BOOST ||
	             motor_state == MOTOR_RUN) &&
	            rpm_log_count < RPM_LOG_CAPACITY)
	        {
	            uint32_t i = rpm_log_count;

	            rpm_log[i].time_ms = now;
	            rpm_log[i].dt_ms = elapsed_ms;
	            rpm_log[i].delta = encoder_delta;
	            rpm_log[i].rpm = motor_rpm;

	            rpm_log[i].duty_percent =
	                (motor_state == MOTOR_BOOST) ? 100U : 50U;

	            rpm_log[i].electrical = electrical_sample;

	            rpm_log[i].electrical_status = ina219_meas_status;

	            rpm_log_count++;
	        }

	        // Prepare next measurement
	        rpm_last_count = count_now;
	        rpm_last_ms = now;
	    }

	    // ==============================================
	    // NON-BLOCKING MOTOR STATE MACHINE
	    // ==============================================



	    now = HAL_GetTick();

	    // Stop motor on sensor failure or overcurrent

	    if ((ina219_meas_status != HAL_OK ||
	         motor_overcurrent_count >=
	         MOTOR_OVERCURRENT_CONFIRM_SAMPLES) &&
	        motor_state != MOTOR_IDLE &&
	        motor_state != MOTOR_DONE)
	    {
	        HAL_GPIO_WritePin(
	            MOTOR_STBY_GPIO_Port,
	            MOTOR_STBY_Pin,
	            GPIO_PIN_RESET);

	        __HAL_TIM_SET_COMPARE(
	            &htim1, TIM_CHANNEL_1, 0);

	        __HAL_TIM_SET_COMPARE(
	            &htim1, TIM_CHANNEL_2, 0);

	        motor_fault_latched = 1U;
	        motor_fault_status = ina219_meas_status;
	        motor_fault_time_ms = HAL_GetTick();

	        if (ina219_meas_status != HAL_OK)
	        {
	            motor_fault_reason = MOTOR_FAULT_SENSOR;
	            motor_fault_current_a = 0.0f;
	        }
	        else
	        {
	            motor_fault_reason = MOTOR_FAULT_OVERCURRENT;
	            motor_fault_current_a =
	                motor_protection_current_a;
	        }

	        motor_state = MOTOR_DONE;
	    }



	    // Automatic I2C recovery with motor disabled
	    if (ina219_consecutive_errors >= 3U &&
	        (motor_state == MOTOR_IDLE ||
	         motor_state == MOTOR_DONE) &&
	        HAL_GPIO_ReadPin(
	            MOTOR_STBY_GPIO_Port,
	            MOTOR_STBY_Pin) == GPIO_PIN_RESET &&
	        __HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_1) == 0U &&
	        __HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_2) == 0U &&
	        (now - i2c_last_recovery_ms) >= 500U)
	    {
	        i2c_last_recovery_ms = now;

	        motor_rearm_required = 1U;
	        i2c_recovery_attempts++;

	        i2c_recovery_status = INA219_Recover();

	        ina219_meas_status = i2c_recovery_status;

	        if (i2c_recovery_status == HAL_OK)
	        {
	            i2c_recovery_successes++;
	            ina219_consecutive_errors = 0;
	        }

	        now = HAL_GetTick();
	    }



	    switch (motor_state)
	    {
	    case MOTOR_IDLE:

	        if (motor_rearm_required)
	        {
	            if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13)
	                == button_idle)
	            {
	                motor_rearm_required = 0U;
	            }

	            break;
	        }

	        if (ina219_meas_status == HAL_OK &&
	            HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13)
	                != button_idle)
	        {
	            state_start_ms = now;
	            motor_state = MOTOR_DEBOUNCE;
	        }

	        break;

	    case MOTOR_DEBOUNCE:

	            if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13)
	                == button_idle)
	            {
	                motor_state = MOTOR_IDLE;
	            }
	            else if ((now - state_start_ms) >= 30U)
	            {
	                // Enable motor driver
	                HAL_GPIO_WritePin(MOTOR_STBY_GPIO_Port,
	                                  MOTOR_STBY_Pin,
	                                  GPIO_PIN_SET);

	                state_start_ms = now;
	                motor_state = MOTOR_WAKEUP;
	            }

	            break;

	        case MOTOR_WAKEUP:

	            if ((now - state_start_ms) >= 2U)
	            {
	                // Reverse direction, 100% PWM
	                __HAL_TIM_SET_COMPARE(&htim1,
	                                      TIM_CHANNEL_1, 0);

	                __HAL_TIM_SET_COMPARE(&htim1,
	                                      TIM_CHANNEL_2, 4200);

	                state_start_ms = now;
	                motor_state = MOTOR_BOOST;
	            }

	            break;

	        case MOTOR_BOOST:

	            if ((now - state_start_ms) >= 500U)
	            {
	                // Reduce PWM to 50%
	                __HAL_TIM_SET_COMPARE(&htim1,
	                                      TIM_CHANNEL_2, 2100);

	                state_start_ms = now;
	                motor_overcurrent_count = 0U;
	                motor_state = MOTOR_RUN;
	            }

	            break;

	        case MOTOR_RUN:

	            if ((now - state_start_ms) >= 2000U)
	            {
	                // Disable motor driver
	                HAL_GPIO_WritePin(MOTOR_STBY_GPIO_Port,
	                                  MOTOR_STBY_Pin,
	                                  GPIO_PIN_RESET);

	                __HAL_TIM_SET_COMPARE(&htim1,
	                                      TIM_CHANNEL_1, 0);

	                __HAL_TIM_SET_COMPARE(&htim1,
	                                      TIM_CHANNEL_2, 0);

	                motor_state = MOTOR_DONE;
	            }

	            break;

	        case MOTOR_DONE:

	            // One-shot test completed
	            break;

	        default:

	            // Disable driver on invalid state
	            HAL_GPIO_WritePin(MOTOR_STBY_GPIO_Port,
	                              MOTOR_STBY_Pin,
	                              GPIO_PIN_RESET);

	            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
	            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0);

	            motor_state = MOTOR_DONE;

	            break;
	    }


	    osDelay(1);

	  }


}


/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM6 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */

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
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */

  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
