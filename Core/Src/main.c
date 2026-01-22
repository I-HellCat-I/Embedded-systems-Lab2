/* USER CODE BEGIN Header */
/**
  * Вариант 2. Таймер с вводом с клавиатуры и звуковым сигналом.
  * Плата: SDK-1.1MC.427 (STM32F427VIT6)
  */
/* USER CODE END Header */
#include "main.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "oled.h"
#include "kb.h"
#include "buzzer.h"
/* USER CODE END Includes */

/* USER CODE BEGIN PV */
// Состояния системы
typedef enum {
    STATE_EDIT_HH,
    STATE_EDIT_MM,
    STATE_EDIT_SS,
    STATE_RUNNING,
    STATE_ALARM
} TimerState_t;

TimerState_t current_state = STATE_EDIT_SS;

// Время таймера
int8_t time_h = 0;
int8_t time_m = 0;
int8_t time_s = 0;

// Для отсчета времени
uint32_t last_tick = 0;

// Мелодия будильника
static uint32_t alarm_notes[] = { N_C5, N_E5, N_G5, N_C6, N_G5, N_E5 };
static uint32_t alarm_tempo[] = { 4, 4, 4, 2, 4, 4 };
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
uint8_t Get_KeyCode(void); // Из kb.c
void Update_Display(void);
void Timer_Logic(void);
/* USER CODE END PFP */

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_USART6_UART_Init();
  MX_TIM1_Init(); // Используем TIM1 для PE9 (Buzzer)

  /* USER CODE BEGIN 2 */
  oled_Init();
  oled_Fill(Black);
  oled_UpdateScreen();

  Buzzer_Init();

  // Карта клавиш SDK-1.1M (3x4)
  // 7 8 9
  // 4 5 6
  // 1 2 3
  // < 0 >  (где < = 10, > = 11)
  /* USER CODE END 2 */

  while (1)
  {
    /* 1. Обработка ввода */
    static uint8_t last_key = 0xFF;
    uint8_t key = Get_KeyCode();

    if (key != 0xFF && key != last_key) {
        // Однократное нажатие
        // Преобразование кода сканирования в значение клавиши
        // Коды из kb.c: 7,8,9,4,5,6,1,2,3,<,0,>
        int8_t digit = -1;
        if (key == 10) digit = 0; // '0'
        else if (key >= 0 && key <= 8) {
             // Карта: 0->7, 1->8, 2->9, 3->4, 4->5, 5->6, 6->1, 7->2, 8->3
             const int8_t map[] = {7,8,9,4,5,6,1,2,3};
             digit = map[key];
        }

        // Логика управления в зависимости от состояния
        switch (current_state) {
            case STATE_EDIT_HH:
            case STATE_EDIT_MM:
            case STATE_EDIT_SS:
                if (digit >= 0) {
                    // Ввод цифр: сдвигаем младший разряд
                    if (current_state == STATE_EDIT_HH) {
                        time_h = (time_h % 10) * 10 + digit;
                        if (time_h > 99) time_h = 99;
                    } else if (current_state == STATE_EDIT_MM) {
                        time_m = (time_m % 10) * 10 + digit;
                        if (time_m > 59) time_m = 59;
                    } else if (current_state == STATE_EDIT_SS) {
                        time_s = (time_s % 10) * 10 + digit;
                        if (time_s > 59) time_s = 59;
                    }
                }
                // Навигация (< = 9, > = 11 в кодах get_keycode)
                if (key == 9) { // Левая кнопка (<) - Старт/Стоп или переключение
                    if (time_h > 0 || time_m > 0 || time_s > 0) {
                        current_state = STATE_RUNNING;
                        last_tick = HAL_GetTick();
                    }
                }
                if (key == 11) { // Правая кнопка (>) - Перебор полей
                    if (current_state == STATE_EDIT_HH) current_state = STATE_EDIT_MM;
                    else if (current_state == STATE_EDIT_MM) current_state = STATE_EDIT_SS;
                    else current_state = STATE_EDIT_HH;
                }
                break;

            case STATE_RUNNING:
                if (key == 9) { // Стоп (пауза)
                    current_state = STATE_EDIT_SS;
                }
                break;

            case STATE_ALARM:
                // Любая клавиша выключает будильник
                Buzzer_Set_Volume(0);
                current_state = STATE_EDIT_SS;
                break;
        }
    }
    last_key = key;

    /* 2. Логика таймера */
    Timer_Logic();

    /* 3. Отрисовка */
    Update_Display();

    HAL_Delay(50); // Антидребезг и разгрузка CPU
  }
}

void Timer_Logic(void) {
    if (current_state == STATE_RUNNING) {
        if (HAL_GetTick() - last_tick >= 1000) {
            last_tick = HAL_GetTick();

            if (time_s > 0) {
                time_s--;
            } else {
                if (time_m > 0) {
                    time_m--;
                    time_s = 59;
                } else {
                    if (time_h > 0) {
                        time_h--;
                        time_m = 59;
                        time_s = 59;
                    } else {
                        // Таймер истек
                        current_state = STATE_ALARM;
                        // Запуск звука
                        Buzzer_Play(alarm_notes, alarm_tempo, 6);
                    }
                }
            }
        }
    }
}

void Update_Display(void) {
    char buff[16];
    oled_Fill(Black);

    // Заголовок
    oled_SetCursor(20, 0);
    if (current_state == STATE_RUNNING) oled_WriteString("TIMER RUN", Font_7x10, White);
    else if (current_state == STATE_ALARM) oled_WriteString("!!! ALARM !!!", Font_7x10, White);
    else oled_WriteString("SET TIMER", Font_7x10, White);

    // Время крупно
    snprintf(buff, sizeof(buff), "%02d:%02d:%02d", time_h, time_m, time_s);
    oled_SetCursor(20, 24);
    oled_WriteString(buff, Font_11x18, White);

    // Курсор редактирования
    if (current_state != STATE_RUNNING && current_state != STATE_ALARM) {
            // Y позиция линии: Y_текста (24) + Высота шрифта (18) + Отступ (2) = 44
            uint8_t line_y = 44;

            // Ширина двух цифр: 11 * 2 = 22 пикселя

            if (current_state == STATE_EDIT_HH) {
                // Подчеркиваем часы (начало в X=20)
                oled_DrawHLine(20, 20 + 22, line_y, White);
            }
            else if (current_state == STATE_EDIT_MM) {
                // Подчеркиваем минуты (пропускаем "HH:") -> смещение 33 пикселя
                // 20 + 33 = 53
                oled_DrawHLine(53, 53 + 22, line_y, White);
            }
            else if (current_state == STATE_EDIT_SS) {
                // Подчеркиваем секунды (пропускаем "HH:MM:") -> смещение 66 пикселей
                // 20 + 66 = 86
                oled_DrawHLine(86, 86 + 22, line_y, White);
            }
        }

    // Подсказки
    oled_SetCursor(0, 54);
    if (current_state == STATE_RUNNING) {
        oled_WriteString("<: STOP", Font_7x10, White);
    } else {
        oled_WriteString("<: START  >: NEXT", Font_7x10, White);
    }

    oled_UpdateScreen();
}

/**
  * @brief System Clock Configuration
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  // Настройка на 168 МГц (максимум для F407/427) или использование HSI
  // Для простоты используем HSI (16 MHz) и PLL
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) {}
}
