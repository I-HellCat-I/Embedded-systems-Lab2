/* Драйвер клавиатуры через PCA9538 (I2C) */
#include "main.h"
#include "pca9538.h"
#include "kb.h"

// Адрес клавиатурного расширителя (из PDF и схемы)
#define KBRD_ADDR 0xE2

HAL_StatusTypeDef Set_Keyboard( void ) {
    HAL_StatusTypeDef ret = HAL_OK;
    uint8_t buf;

    // Сброс инверсии
    buf = 0;
    ret = PCA9538_Write_Register(KBRD_ADDR, POLARITY_INVERSION, &buf);
    if( ret != HAL_OK ) return ret;

    // Выходной порт в 0
    buf = 0;
    ret = PCA9538_Write_Register(KBRD_ADDR, OUTPUT_PORT, &buf);

    return ret;
}

uint8_t Check_Row( uint8_t  Nrow ) {
    uint8_t Nkey = 0x00;
    HAL_StatusTypeDef ret = HAL_OK;
    uint8_t buf;
    uint8_t kbd_in;

    Set_Keyboard();

    // Настраиваем ряд как выход (0), остальные как входы (1), столбцы - входы
    // Nrow содержит 0 в нужном бите ряда
    buf = Nrow;
    ret = PCA9538_Write_Register(KBRD_ADDR, CONFIG, &buf);
    if( ret != HAL_OK ) return 0;

    // Читаем состояние
    ret = PCA9538_Read_Inputs(KBRD_ADDR, &buf);
    if( ret != HAL_OK ) return 0;

    // Маска столбцов (биты 4, 5, 6 по схеме SDK-1.1M)
    kbd_in = buf & 0x70;

    // Если какой-то бит столбца стал 0, значит кнопка нажата
    if( kbd_in != 0x70) {
        if( !(kbd_in & 0x10) ) Nkey = 0x04; // Столбец 1
        if( !(kbd_in & 0x20) ) Nkey = 0x02; // Столбец 2
        if( !(kbd_in & 0x40) ) Nkey = 0x01; // Столбец 3
    }
    else Nkey = 0x00;

    return Nkey;
}

uint8_t Get_KeyCode(void)
{
  // Сканируем 4 ряда.
  // Биты рядов на PCA9538: P0, P1, P2, P3.
  // 0xFE = 1111 1110 (Row 0 active low)
  // 0xFD = 1111 1101 (Row 1 active low)
  // 0xFB = 1111 1011 (Row 2 active low)
  // 0xF7 = 1111 0111 (Row 3 active low)
  const uint8_t row_constants[4] = {0xFE, 0xFD, 0xFB, 0xF7};

  for (uint8_t row = 0; row < 4; row++) {
    uint8_t col_code = Check_Row(row_constants[row]);
    if (col_code != 0x00) {
      uint8_t col;
      switch (col_code) {
          case 0x01: col = 2; break;
          case 0x02: col = 1; break;
          case 0x04: col = 0; break;
          default: return 0xFF;
      }
      // Возвращаем код 0..11
      // row 0: 0,1,2
      // row 1: 3,4,5
      // ...
      return (uint8_t)(row * 3 + col);
    }
  }
  return 0xFF;
}
