# Overcurrent Protection Validation

Date: 2027-01-02
Board: STM32 NUCLEO-F446RE
Current sensor: INA219

## Protection parameters

- BOOST threshold: 400 mA
- RUN threshold: 100 mA
- Confirmation: 2 consecutive samples
- Sampling period: 100 ms

These are provisional software thresholds for prototype validation.

## Controlled fault injection

Test performed with motor and external motor supply disconnected.

- Simulated current: 200 mA during RUN
- Fault reason: MOTOR_FAULT_OVERCURRENT
- Fault latch: 1
- Consecutive overcurrent samples: 2
- RPM log count: 12
- INA219 errors: 0
- STBY: 0
- PWM CCR1 and CCR2: 0

A second button press did not restart the sequence.

## Logic analyzer validation

- D0: STBY
- D1: PWM CH2
- D2: PWM CH1
- Sample rate: 100 kHz
- BOOST duration: approximately 500 ms
- RUN duration before shutdown: approximately 680 ms
- Total STBY active duration: approximately 1.18 s

Early shutdown and no subsequent output reactivation observed.

## Regression tests

Fault injection disabled.

Both disconnected-motor and powered-motor tests completed
with 25 samples, zero sensor errors, zero fault latch,
and disabled motor outputs at completion.

During the powered test, acceleration, speed reduction
and automatic stopping were observed.

## Conclusion

PASS: simulated overcurrent detection.
PASS: early physical command signal shutdown.
PASS: fault latching and no automatic restart.
PASS: nominal motor operation without unwanted shutdown.

Limitations: real overcurrent, BOOST fault detection and
isolated transient rejection have not been validated.
Software monitoring does not replace fast hardware protection.
