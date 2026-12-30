# MotorCare RT

Embedded motor monitoring, control and protection
system based on STM32F446RE.

## Hardware

- STM32 NUCLEO-F446RE
- DRV8833 motor driver
- N20 DC geared motor with quadrature encoder
- 5 V motor power supply
- USB logic analyzer (24 MHz, 8 channels)

## Validated milestones

| Test | Status |
|---|---|
| Manual bidirectional motor control | Passed |
| TIM1 PWM at 20 kHz, 25% duty cycle | Passed |
| PWM validation using PulseView | Passed |
| Motor startup at 100% duty cycle | Passed |
| Speed reduction from 100% to 50% | Passed |
| Bidirectional STM32 motor control | Passed |
| Automatic timed stop | Passed |

## Pin assignment

| STM32 | Function |
|---|---|
| PA8 | TIM1_CH1 / AIN1 |
| PA9 | TIM1_CH2 / AIN2 |
| PB5 | Driver standby |

## Development environment

- STM32CubeIDE 2.2.0
- STM32CubeMX
- STM32Cube HAL
- C
- PulseView and ST-LINK debugger

## Test evidence

Logic analyzer recordings are stored in tests/.

## Roadmap

- [x] Hardware bring-up
- [x] PWM validation
- [x] Open-loop motor control
- [ ] Encoder integration and RPM measurement
- [ ] PID speed control
- [ ] Sensor acquisition and motor protection
- [ ] FreeRTOS integration
- [ ] STM32-ESP32 communication

## Author

Bilal Bennasser
Master 2E2I - Embedded Systems

## Current test configuration

The current firmware runs a one-shot motor test
triggered by the B1 user button.

The motor starts at 100% duty cycle for 500 ms,
then runs at 50% for 2 seconds before stopping.

Both rotation directions were tested separately.
Starting directly at 50% did not produce rotation.
RPM and current have not been measured yet.
