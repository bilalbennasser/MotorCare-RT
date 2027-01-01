/*
 * ina219.h
 *
 *  Created on: Jan 1, 2027
 *      Author: Bilal Bennasser
 */

#ifndef INA219_H
#define INA219_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

#define INA219_ADDR_7BIT  0x40U
#define INA219_REG_CONFIG 0x00U
#define INA219_REG_CALIBRATION 0x05U

#define INA219_CONFIG_VALUE 0x1E67U
#define INA219_CAL_VALUE    3280U

#define INA219_CURRENT_LSB_A   0.0001f
#define INA219_POWER_LSB_W     0.002f


#define INA219_REG_SHUNT_VOLTAGE  0x01U
#define INA219_REG_BUS_VOLTAGE    0x02U
#define INA219_REG_CURRENT        0x04U


HAL_StatusTypeDef INA219_ReadRegister(
    I2C_HandleTypeDef *hi2c,
    uint8_t reg,
    uint16_t *value);

HAL_StatusTypeDef INA219_WriteRegister(
    I2C_HandleTypeDef *hi2c,
    uint8_t reg,
    uint16_t value);

HAL_StatusTypeDef INA219_Init(
    I2C_HandleTypeDef *hi2c);


typedef struct
{
    float bus_voltage_v;
    float shunt_voltage_mv;
    float current_a;
    float power_w;
} INA219_Measurements_t;

HAL_StatusTypeDef INA219_ReadMeasurements(
    I2C_HandleTypeDef *hi2c,
    INA219_Measurements_t *measurements);

#endif /* INC_INA219_H_ */
