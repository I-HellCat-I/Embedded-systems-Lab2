#include "buzzer.h"
#include "tim.h"

// Таймер настроен на 1 МГц (Prescaler = 168-1 или 168МГц/X)
// Counter Clock = 1 000 000 Гц

void Buzzer_Init (void) {
    // Включаем PWM выход (но Pulse = 0, поэтому звука нет)
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    // Для Advanced Timers (TIM1/TIM8) нужен MOE бит для вывода
    HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
}

void Buzzer_Set_Freq (uint16_t freq) {
    if (freq == 0) return;

    // ARR = (Clock / Freq) - 1
    // Clock = 1 000 000
    uint32_t arr = (1000000 / freq) - 1;
    uint32_t ccr = arr / 2; // 50% скважность

    __HAL_TIM_SET_AUTORELOAD(&htim1, arr);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ccr);
}

void Buzzer_Set_Volume (uint16_t volume) {
    if (volume > 0) {
        // Восстанавливаем скважность 50% от текущего ARR
        uint32_t arr = __HAL_TIM_GET_AUTORELOAD(&htim1);
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, arr / 2);
    } else {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
    }
}

void Buzzer_Play (uint32_t* melody, uint32_t* delays, uint16_t len) {
    for(int i = 0; i < len; i++) {
        if (melody[i] != 0) {
            Buzzer_Set_Freq(melody[i]);
            Buzzer_Set_Volume(BUZZER_VOLUME_MAX);
        } else {
            Buzzer_Set_Volume(BUZZER_VOLUME_MUTE);
        }

        // Длительность ноты
        HAL_Delay(1000 / delays[i]);

        // Пауза между нотами
        Buzzer_Set_Volume(BUZZER_VOLUME_MUTE);
        HAL_Delay(20);
    }
}
