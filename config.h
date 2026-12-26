// Build-time options and hardware constants for the MPPT buck controller.
#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// ======================================================================================
// Options you may change (each can also be set with -D on the compiler command line)
// ======================================================================================

// Duty cycle dithering.
//   1 = the 6 bit timer duty is refined to about 10 bits by alternating between two adjacent
//       duty values over a block of PWM cycles (spread out so the ripple stays at high frequency).
//       A small extra current ripple results, but the current can be regulated in fine steps.
//   0 = plain duty cycle, as many steps as the timer period allows (64 at 250 kHz). One step is
//       then 1.6 % of duty, which on a stiff battery is several amps of current per step: the
//       current and voltage limits will hunt by about one step.
#ifndef USE_DITHER
#define USE_DITHER    1
#endif
#ifndef DITHER_BITS
#define DITHER_BITS   4           // 1..4 extra duty bits, used only when USE_DITHER is 1
#endif

// PWM period in timer counts at 16 MHz:  64 = 250 kHz,  80 = 200 kHz,  53 = about 300 kHz.
#ifndef PWM_PERIOD
#define PWM_PERIOD    64
#endif

// PWM cycles per interrupt "block" (one ADC sample and one dither step per block).
#ifndef BLOCK_PERIODS
#define BLOCK_PERIODS 16
#endif

// 1 = include the periodic global MPP sweep (SWEEP=minutes). It needs about 0.5 KB more flash: the
// program then uses all but about 110 bytes of the 8 KB (about 620 bytes are free without it).
#ifndef USE_SWEEP
#define USE_SWEEP     0
#endif

// Frames (about 1 ms each) between MPPT steps. A power of two: 32 frames = about 33 ms.
#ifndef MPPT_FRAMES_LOG2
#define MPPT_FRAMES_LOG2 5
#endif

#ifndef DMAX_PERMILLE
#define DMAX_PERMILLE 950         // highest duty the controller may use
#endif
#ifndef DMIN_PERMILLE
#define DMIN_PERMILLE 30          // lowest duty while running
#endif

// ======================================================================================
// Hardware (see the circuit drawings)
// ======================================================================================

// ADC channels:  PC4 = AIN2 output voltage amp,  PD2 = AIN3 output current amp,  PD3 = AIN4 input divider
#define CH_VOUT 2
#define CH_IOUT 3
#define CH_VIN  4

// Default calibration, from the nominal circuit values. Each is "unit per 1/16 ADC step" times 4096.
// These match: voltage amp R1 = R3 = 100k, R2 = R4 = 18k (gain 0.18); current amp R1 = R3 = 1.8k,
// R2 = R4 = 100k (gain 55.6), shunt 5 mOhm, input divider 100k / 22k.
//   Vout: 5 V / 1024 / 0.18                                 = 27.1 mV per step
//   Iout: 5 V / 1024 / (5 mOhm x 55.6 = 0.278 V per A)      = 17.6 mA per step; zero current = 0.25 V
//   Vin : 5 V / 1024 x (100k + 22k) / 22k                   = 27.08 mV per step
// Other resistor values: GV = 1250 / G_vout            (G_vout = R2 / R1 of the voltage amp)
//                        GI = 250000 / G_iout           (G_iout = R2 / R1 of the current amp, shunt 5 mOhm)
// You can also leave these and use the calibration commands (CALVOUT, CALI): they correct any gain.
// If the EEPROM already holds the old values, type DEFAULTS once after flashing.
#define GV_DEFAULT      6944
#define GI_DEFAULT      4500
#define GVIN_DEFAULT    6932
#define IZERO_DEFAULT   819         // 0.25 V reference at the current amp, in 1/16 steps

// ======================================================================================
// Derived values (do not edit)
// ======================================================================================

#if USE_DITHER
  #if (DITHER_BITS < 1) || (DITHER_BITS > 4)
    #error DITHER_BITS must be 1 to 4
  #endif
  #define FRAC_BITS DITHER_BITS
#else
  #define FRAC_BITS 0
#endif

#define FRAME_BLOCKS 16                                  // ADC slots per measurement frame
#define N_VOUT 4                                         // samples per frame, see adc.c
#define N_IOUT 8
#define N_VIN  4

#define BLOCK_US    (BLOCK_PERIODS * PWM_PERIOD / 16)    // block length in microseconds
#define FRAME_US    (FRAME_BLOCKS * BLOCK_US)            // about 1.02 ms at 250 kHz

// Duty is handled in "units" of 1 / DUTY_FULL. With dithering DUTY_FULL = 1024.
#define DUTY_FULL   ((uint16_t)(PWM_PERIOD << FRAC_BITS))
#define DUTY_MAX    ((uint16_t)(((uint32_t)DUTY_FULL * DMAX_PERMILLE) / 1000))
#define DUTY_MIN    ((uint16_t)(((uint32_t)DUTY_FULL * DMIN_PERMILLE + 999) / 1000))

// x is a duty change in 1/1024 steps; the result is in duty units (at least 1). See pwm.c.
uint16_t scale1024(uint32_t x);
#define SCALE1024(x) scale1024(x)

// If the main loop does not run for this long the PWM is cut by the interrupt itself.
#define HB_LIMIT_BLOCKS ((uint16_t)(100000UL / BLOCK_US))

#endif
