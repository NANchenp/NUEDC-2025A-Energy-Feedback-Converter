/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    adc.h
  * @brief   This file contains all the function prototypes for
  *          the adc.c file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __ADC_H__
#define __ADC_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

extern ADC_HandleTypeDef hadc1;

extern ADC_HandleTypeDef hadc2;

/* USER CODE BEGIN Private defines */
#define ADC_REF_VOLT            3.3f
#define ADC_FULL_SCALE_12B      4096.0f
#define ADC_LSB_TO_VOLT         0.0008056640625f    /* 3.3f / 4096.0f */

extern uint16_t ADC1_Value[5];
extern uint16_t ADC2_Value[2];

/* 差分线电压与两级相电流 ADC 通道电压读取接口 (单位: V) */
float ADC_GetVolt_UAB_Pos(void);        /* PA0 (ADC1_IN1): 线电压 UAB 差分正端 */
float ADC_GetVolt_UAB_Neg(void);        /* PA1 (ADC1_IN2): 线电压 UAB 差分负端 */
float ADC_GetVolt_UBC_Pos(void);        /* PA2 (ADC1_IN3): 线电压 UBC 差分正端 */
float ADC_GetVolt_UBC_Neg(void);        /* PA3 (ADC1_IN4): 线电压 UBC 差分负端 */
float ADC_GetVolt_Conv1CurrA(void);     /* PC0 (ADC1_IN6): 变流器 1 输出线电流 I1 (A相) */
float ADC_GetVolt_Conv2CurrA(void);     /* PA6 (ADC2_IN3): 变流器 2 回馈相电流 IA */
float ADC_GetVolt_Conv2CurrC(void);     /* PA5 (ADC2_IN13): 变流器 2 回馈相电流 IC */
/* USER CODE END Private defines */

void MX_ADC1_Init(void);
void MX_ADC2_Init(void);

/* USER CODE BEGIN Prototypes */

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __ADC_H__ */

