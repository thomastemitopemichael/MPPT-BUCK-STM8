// STM8S003F3 MPPT controller for a buck converter with a low-side switch (output ground floating).
//
// The battery's positive terminal shares the panel's positive rail. A low-side N-MOSFET switches the
// inductor current, a Schottky diode returns it to the positive rail. The controller sits on the
// input ground and measures through LM358 amplifiers (the shunt is in the battery negative lead).
//
// What it does: tracks the panel's maximum power point (perturb and observe, with an optional
// periodic global sweep), limits battery voltage and current, and runs bulk / absorption / float
// charging. Everything is set over the serial port (9600 baud) and kept in the EEPROM.
//
// Files:
//   main.c       entry point and the interrupt vector
//   config.h     build options: dithering on or off, PWM frequency, limits; hardware constants
//   app.c        start-up and the main loop
//   charger.c    state machine: start conditions, limiters, stages, retries
//   mppt.c       perturb and observe tracker and the global sweep
//   protect.c    fault detection (over-voltage; the over-current trip is in the interrupt)
//   sense.c      ADC frames -> volts / amps / power, calibration
//   adc.c        ADC sampling driven by the block interrupt
//   pwm.c        TIM1 PWM, dithering, and the block interrupt
//   safety.c     independent watchdog and the PWM dead-man timer
//   settings.c   settings in the EEPROM
//   commands.c   serial commands and telemetry
//   led.c        status LED
//   uart.c       text output without printf
//   timebase.c   microsecond / millisecond / second clock (TIM2)
//   eeprom.c, regs.h
//
// Pins (TSSOP20):
//   PC6 (pin 16)  PWM to the gate driver (TIM1_CH1: option byte AFR0 must be set)
//   PC4 (pin 14)  AIN2  output voltage amp
//   PD2 (pin 19)  AIN3  output current amp
//   PD3 (pin 20)  AIN4  input voltage divider
//   PD5 (pin 2)   UART TX         PD6 (pin 3)  UART RX        9600 baud
//   PD4 (pin 1)   status LED
//
// Status LED:  one short flash every 3 s = idle        fast blinking = bulk (tracking)
//              long blinks = absorption                one flash per second = float
//              three quick blinks = fault
//
// Serial commands (NAME=value, Enter after each line; volts and amps may have decimals):
//   VABS=14.4  VFLOAT=13.6  IMAX=10  VINMIN=8  VBATMIN=6  TAIL=0.5  ABSMIN=120  MPPTSTEP=4 (per mille)
//   SWEEP=10 (minutes between global sweeps, 0 = off; only if USE_SWEEP is 1 in config.h)
//   TELE=2 (seconds between status lines, 0 = off)      ENABLE=1|0
//   MANUAL=1 with DUTY=500 (per mille) for bench tests; the limits stay active
//   CALVOUT=13.25  CALVIN=19.8  CALI=5.0 (meter readings)   ZERO (converter off, no battery current)
//   CLEAR (faults)   DEFAULTS   STATUS   HELP
// Changing a limit restarts the converter (it stops for about 5 s).
//
// Calibration: with the converter off, type ZERO. Then CALVOUT and CALVIN with the readings of your
// meter, and CALI with the battery current from a meter while charging (at least 0.5 A).
//
// Protection: the PWM interrupt cuts the output if one current reading exceeds 1.3 x IMAX + 1 A, or
// if the main loop stops for 100 ms. The main loop stops it for battery over-voltage, input
// collapse or a missing battery, and retries (a latched fault needs CLEAR). A watchdog resets the chip.
#include "app.h"
#include "pwm.h"

// TIM1 update interrupt: every block of PWM cycles
void tim1_isr(void) __interrupt(11) {
    block_isr();
}

void main(void) {
    app_setup();
    for (;;) app_loop();
}
