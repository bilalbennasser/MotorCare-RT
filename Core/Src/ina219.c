/*
 * ina219.c
 *
 *  Created on: Jan 1, 2027
 *      Author: Bilal Bennasser
 */
#include "ina219.h"


volatile uint16_t ina219_debug_bus_raw = 0;

volatile HAL_StatusTypeDef ina219_debug_bus_status =
    HAL_BUSY;

volatile uint32_t ina219_cnvr_miss_count = 0;


HAL_StatusTypeDef INA219_ReadRegister(
    I2C_HandleTypeDef *hi2c,
    uint8_t reg,
    uint16_t *value)
{
    uint8_t data[2] = {0};

    if (hi2c == NULL || value == NULL)
    {
        return HAL_ERROR;
    }

    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(
        hi2c,
        INA219_ADDR_7BIT << 1,
        reg,
        I2C_MEMADD_SIZE_8BIT,
        data,
        2,
        5);

    if (status == HAL_OK)
    {
        *value = ((uint16_t)data[0] << 8) | data[1];
    }

    return status;
}

HAL_StatusTypeDef INA219_WriteRegister(
    I2C_HandleTypeDef *hi2c,
    uint8_t reg,
    uint16_t value)
{
    if (hi2c == NULL)
    {
        return HAL_ERROR;
    }

    uint8_t data[2];

    data[0] = (uint8_t)(value >> 8);
    data[1] = (uint8_t)value;

    return HAL_I2C_Mem_Write(
        hi2c,
        INA219_ADDR_7BIT << 1,
        reg,
        I2C_MEMADD_SIZE_8BIT,
        data,
        2,
        100);
}


HAL_StatusTypeDef INA219_Init(
    I2C_HandleTypeDef *hi2c)
{
    HAL_StatusTypeDef status;

    // Configure INA219
    status = INA219_WriteRegister(
        hi2c,
        INA219_REG_CONFIG,
        INA219_CONFIG_VALUE);

    if (status != HAL_OK)
    {
        return status;
    }

    // Program calibration register
    return INA219_WriteRegister(
        hi2c,
        INA219_REG_CALIBRATION,
        INA219_CAL_VALUE);
}



HAL_StatusTypeDef INA219_ReadMeasurements(
    I2C_HandleTypeDef *hi2c,
    INA219_Measurements_t *measurements)
{
    uint16_t bus_raw = 0;
    uint16_t shunt_raw = 0;
    uint16_t current_raw = 0;
    HAL_StatusTypeDef status;

    if (hi2c == NULL || measurements == NULL)
    {
        return HAL_ERROR;
    }

    // Read bus voltage
    status = INA219_ReadRegister(
        hi2c, INA219_REG_BUS_VOLTAGE, &bus_raw);

    ina219_debug_bus_status = status;
    ina219_debug_bus_raw = bus_raw;

    if (status != HAL_OK)
        return status;

    // Check math overflow
    if (bus_raw & 0x0001U)
        return HAL_ERROR;

    // Check conversion ready
    if (!(bus_raw & 0x0002U))
    {
        ina219_cnvr_miss_count++;
        return HAL_BUSY;
    }
    // Read shunt voltage
    status = INA219_ReadRegister(
        hi2c, INA219_REG_SHUNT_VOLTAGE, &shunt_raw);

    if (status != HAL_OK)
        return status;

    // Read current
    status = INA219_ReadRegister(
        hi2c, INA219_REG_CURRENT, &current_raw);

    if (status != HAL_OK)
        return status;

    // Convert raw values
    measurements->bus_voltage_v =
        (float)(bus_raw >> 3) * 0.004f;

    measurements->shunt_voltage_mv =
        (float)((int16_t)shunt_raw) * 0.01f;

    measurements->current_a =
        (float)((int16_t)current_raw) *
        INA219_CURRENT_LSB_A;

    measurements->power_w =
        measurements->bus_voltage_v *
        measurements->current_a;

    return HAL_OK;
}
