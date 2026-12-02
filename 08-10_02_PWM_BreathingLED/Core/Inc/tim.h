/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    tim.h
  * @brief   Header for tim.c: TIM6 1 ms tick and TIM10_CH1 PWM.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __TIM_H__
#define __TIM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern TIM_HandleTypeDef htim6;
extern TIM_HandleTypeDef htim10;

void MX_TIM6_Init(void);
void MX_TIM10_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __TIM_H__ */
