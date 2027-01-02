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

## Quadrature encoder validation - 2026-12-30

- Encoder supply voltage: 3.31 V.
- Both encoder channels validated using PulseView.
- Sampling rate: 100 kHz.
- Quadrature phase shift: approximately 90 degrees.
- Signal frequency at 50% motor PWM: approximately 150 Hz.
- Estimated output speed: 43 RPM, assuming 7 pulses
  per channel per motor revolution and a 30:1 gear ratio.
- Encoder resolution and gear ratio are not yet calibrated.
- STM32 hardware encoder acquisition is pending.

Capture: tests/Encoder_AB_50percent_2026-12-30.sr

## STM32 hardware encoder acquisition - 2026-12-30

- TIM2 configured in 32-bit quadrature encoder mode (x4).
- PA0 (CN8 A0): encoder C1.
- PA1 (CN8 A1): encoder C2.
- Encoder supply: 3.3 V.
- Firmware compiled without errors or warnings.
- Encoder mode register verified through ST-LINK.
- Manual rotation tested in both directions with
  motor power disconnected.
- Counter values observed: 4294967203 and 50.
- Reverse rotation produced a change of +143 counts
  across the 32-bit counter rollover.

Encoder resolution calibration and real-time RPM
calculation are pending.

## Non-blocking motor control and RPM monitoring

Validated on 2026-12-30 using the STM32F446RE.

- Non-blocking motor state machine using HAL_GetTick().
- TIM2 quadrature encoder acquisition (x4).
- Experimental encoder resolution: 813.4 counts
  per output shaft revolution.
- Signed RPM calculation every 100 ms.
- 32-sample RAM logging buffer.
- Automatic motor shutdown after the test sequence.

### Motor test results

| Parameter | Result |
|---|---:|
| Recorded samples | 25 |
| Sampling interval | 100 ms |
| Speed near end of 100% PWM phase | 409.1 RPM |
| Speed near end of 50% PWM phase | 70.8 RPM |
| Peak measured speed | 412.34 RPM |

The motor started, slowed down and stopped automatically.
The encoder resolution remains provisional.
Independent speed measurement and closed-loop control
have not yet been validated.

Test evidence:
- tests/FSM_Motor_Sequence_2026-12-30.sr
- tests/RPM_Motor_100_50_2026-12-30.csv

## RPM cross-validation - 2026-12-30

STM32 TIM2 and an external logic analyzer were used
simultaneously during the same motor test.

| Measurement | Result |
|---|---:|
| TIM2 encoder counts per 100 ms | -96 |
| Expected encoder frequency per channel | 240 Hz |
| Observed encoder period | Approx. 4.17 ms |
| STM32 speed magnitude | 70.81 RPM |
| Logic analyzer speed estimate | Approx. 70.8 RPM |

The results are consistent with quadrature x4 acquisition.
Two motor tests produced a final speed of approximately
70.8 RPM at 50% PWM under the tested conditions.

Absolute speed accuracy still depends on the provisional
encoder calibration of 813.4 counts per output revolution.

Evidence:
- tests/RPM_Crosscheck_TIM2_LA_2026-12-30.csv
- tests/RPM_Crosscheck_TIM2_LA_2026-12-30.sr

## INA219 current and voltage monitoring

- Custom C driver using STM32 HAL I2C.
- I2C1 at 100 kHz: PB8 (SCL), PB9 (SDA).
- INA219 address: 0x40.
- Register read/write and configuration verified.
- Bus voltage range: 16 V.
- Shunt voltage range: +/-320 mV.
- Hardware averaging: 16 samples.
- Empirical calibration register: 3280.
- Current LSB: 100 uA.

### Experimental calibration results

| Test | INA219 | Multimeter |
|---|---:|---:|
| Before calibration | 28.1 mA | 22.5 mA |
| After calibration at 5 V | 20.3 mA | 20.3 mA |
| After calibration at 3.3 V | 14.7 mA | 14.7 mA |

Tests performed with a measured 220-ohm resistor.

The nominal calibration produced a systematic current
measurement discrepancy. An empirical correction was
applied and checked at two low-current operating points.

Motor-current accuracy and protection thresholds
remain to be validated.

Test data: tests/INA219_Calibration_2027-01-01.csv

## Periodic motor telemetry

Motor speed and electrical measurements are recorded
every 100 ms in a shared RAM buffer.

- Signed RPM and encoder delta
- PWM duty cycle
- Bus voltage, supply current and calculated power
- INA219 measurement status
- Motor shutdown on invalid sensor readings implemented

### First instrumented motor test

- 25 valid samples, zero reported I2C errors.
- Maximum sampled speed: 410.13 RPM.
- Maximum sampled supply current: 255.4 mA.
- Minimum bus voltage: 4.388 V.
- Maximum calculated power: 1.121 W.
- Final speed at 50% PWM: approximately 72.3 RPM.
- Automatic timed stop confirmed.

Test data: tests/Motor_Telemetry_2027-01-01.csv

An I2C BUSY condition was observed during power-supply
hot-plugging. Initialization with a stable supply
allowed the subsequent tests to complete.

Automatic I2C recovery, motor-current accuracy and
fault-triggered protection remain to be validated.

## Sensor fault injection and shutdown validation

A controlled software fault was injected during
the 50% PWM phase, with the motor disconnected.

Results:
- Fault detected and latched.
- STBY returned to LOW.
- Both PWM compare registers returned to zero.
- 11 telemetry samples recorded.
- Last sample status: HAL_ERROR.
- Logic analyzer confirmed early shutdown after
  approximately 1.1 seconds instead of 2.5 seconds.

Fault injection is disabled by default.

Regression test:
- 25 telemetry samples recorded.
- No fault latched.
- Normal sequence completed.

This validates the control response to a simulated
sensor fault, not a physical I2C bus failure.

Logic analyzer evidence:
tests/Fault_Injection_INA219_2027-01-01.sr
tests/Fault_Injection_INA219_2027-01-01.pvs

## I2C Communication Recovery

The firmware implements bounded I2C peripheral recovery
after three consecutive INA219 communication errors.

Recovery includes:

- Motor-disabled recovery conditions.
- Bounded 5 ms wait for SCL and SDA release.
- I2C1 peripheral reset and reinitialization.
- INA219 reconfiguration and calibration verification.
- Measurement acquisition restart.
- Recovery counters and diagnostic status.
- Button release requirement before rearming.

### Validation

Three controlled NACK errors were injected using an invalid
I2C address. One successful recovery was recorded, followed
by successful measurement acquisition and a complete control
sequence without a connected motor.

A regression test with error injection disabled completed
with zero sensor errors.

Test report: [I2C Recovery Validation](tests/I2C_Recovery_2027-01-02.md)

Physical stuck-low bus recovery remains unvalidated.

## Software Overcurrent Protection

- Separate provisional BOOST and RUN current thresholds.
- Overcurrent confirmation using two consecutive samples.
- Automatic PWM and STBY shutdown.
- Fault reason, current and timestamp recording.
- Latched fault and restart prevention.

Controlled software fault injection was validated using
debugger measurements and logic analyzer captures.

The nominal powered-motor regression test completed
without unwanted shutdown or INA219 communication errors.

[Test report](tests/Overcurrent_Validation_2027-01-02.md)

The thresholds are provisional and physical overcurrent
protection performance remains unvalidated.

## FreeRTOS Integration

The existing validated motor control firmware was migrated
to a CMSIS-RTOS v2 task using FreeRTOS, with TIM6 as HAL
timebase and SysTick as the RTOS timebase.

Scheduler startup, nominal motor operation, controlled
sensor failure, overcurrent injection and I2C recovery
were retested.

[FreeRTOS integration report](tests/FreeRTOS_Integration_2027-01-02.md)

This milestone uses a single application task.
Multi-task architecture remains under development.
