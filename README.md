# STM8 MPPT controller for a low-side-switch buck converter

Firmware for an STM8S003F3 that charges a battery from a solar panel. It tracks the panel's maximum
power point, limits the battery voltage and current, and runs bulk / absorption / float charging.

The code has been built with SDCC for the STM8 and tested on a PC against a simulated panel, converter
and battery. **It has not been run on real hardware yet.** Bring it up carefully (see the end).

Contents: 1 Power stage, 2 Sensor circuits, 3 Pins, 4 How the code works, 5 Settings and commands,
6 Build options, 7 Calibration, 8 Bring-up, 9 Limitations.

---------------------------------------------------------------------------------------------------

## 1. Power stage

```
 PV +  ──┬──────────────┬───────────────┬─────────────  A  (common +)
         │              │               │               │
        Cin             D               │               │
         │          (Schottky,          │               │
 PV −    │         cathode to A)        │         Battery +  = B
 = GND_in│              │               │               │
         │              ├── SW ── L ────┴── Out− ───[ shunt 5 mΩ ]── Battery −
         │              │  (10 µH)          (floating)
         └──────────── Q (N-MOSFET, source on GND_in)
                        ▲
                  gate driver ◄── PC6 (PWM)
```

* The battery's positive terminal is on the same rail as the panel's positive (A, then B).
* The low-side MOSFET Q connects the switch node SW to GND_in (the controller's ground).
* The inductor goes from SW to the output ground node Out−. The diode returns SW to rail A.
* The output capacitor Cout sits between B and Out−.
* The battery's negative terminal is **not** connected to GND_in. It sits at about Vin − Vout above
  it (for example 6 V above GND_in at 20 V in and 14 V out). Keep scope grounds and other equipment
  that is tied to GND_in away from the battery negative.
* Transfer ratio is the usual buck one: Vout = D × Vin.
* The 5 mΩ shunt is in the **battery negative lead**, between the battery negative terminal and Out−.
  There the common-mode voltage is only Vin − Vout (about 1 to 20 V), which an LM358 powered from
  rail A can read directly with a gain of 50.

Suggested parts (check the datasheets):

| Part | Needs |
|---|---|
| Q | 40 V, logic level (Rds(on) rated at 4.5 V), 10 mΩ or lower, low gate charge |
| Gate driver | 4.5 V or higher supply, for example MCP1407; 4.7 to 10 Ω gate resistor; **10 kΩ pull-down on its input** so Q stays off while the STM8 resets |
| L | 10 µH, 15 A saturation (ripple about 2.4 A at 24 V in, 250 kHz) |
| D | 40 V Schottky, 10 A or more |
| Cin, Cout | low ESR; Cin carries pulsed current |
| Protection | fuse at the battery, TVS across the input, RC snubber on the switch node. If Q ever fails shorted the panel voltage goes straight to the battery, so a crowbar or disconnect is worth considering |

Power supplies:

* A small buck converter from the panel input down to about 7 V, then a precision 5 V regulator
  (for example LP2950-5.0). The STM8, the ADC reference and the amplifiers' reference use the 5 V rail;
  the gate driver can take the 7 V rail.
* The LM358 amplifiers run from rail A (up to 24 V, through a small filter, see 2.5), referenced to GND_in.
* The ADC measures against its supply, so the accuracy of the 5 V rail is the accuracy of every reading.
  The calibration commands correct the rest.

---------------------------------------------------------------------------------------------------

## 2. Sensor circuits

Three analog signals go to the STM8 ADC. Because the amplifiers run from up to 24 V, **every ADC input
needs a series resistor of at least 4.7 kΩ, a capacitor to ground and a 5.1 V clamp (zener, or a
Schottky to the 5 V rail)**, otherwise a fault could put 20 V on the pin.

### 2.1 Output voltage (PC4, AIN2)

Difference amplifier, gain 0.18 with R2 = R4 = 18k (0.2 with 20k, see 2.4):

```
                         ┌───────────── R2 18k ──────────────┐
                         │                                   │
 Battery − ──R1 100k─────┴──(−)┐                              │
                               │ LM358 ───── Vo ──────────────┴── 4.7k ── PC4
 B (battery +) ─R3 100k──┬─(+)─┘                              (+ 100 nF to GND, + clamp)
                         │
                        R4 18k
                         │
                       GND_in
```

* **Vo = 0.2 × (B − battery −).** A 14.4 V battery gives 2.88 V.
* B sits at the supply rail, which is above the amplifier's input range, so the inputs must stay divided:
  the (+) input only sees B × 18/118 = 0.15 × B (3.7 V at 24 V) — within range with the amplifier
  supplied from rail A. (An LM358's inputs can go to about 1.5 V below its supply.)
* Use 0.1 % resistors for R1 to R4: the common-mode voltage is about 20 V and a 1 % mismatch would
  create an error of several hundred millivolts.
* Add about 1 nF across the two amplifier inputs.
* ADC step: 5 V / 1024 / 0.2 = 24.4 mV, improved to about 6 mV by averaging in the firmware.

### 2.2 Battery current (PD2, AIN3)

Difference amplifier, gain 55.6 with R1 = R3 = 1.8k and R2 = R4 = 100k (gain 50 with 2k, see 2.4), reading the shunt in the battery negative lead:

```
                         ┌───────────── R2 100k ─────────────┐
                         │                                   │
 Out− (L side) ──R1 1.8k───┴──(−)┐                              │
                               │ LM358 ───── Vo ──────────────┴── 4.7k ── PD2
 Battery − ──────R3 1.8k───┬─(+)─┘                              (+ 47 nF to GND, + clamp)
 (shunt between          │
  these two nodes)      R4 100k
                         │
                       Vref 0.25 V (buffered)
```

* The shunt is between the **battery negative terminal** and **Out−**. Current flows from the battery
  negative through the shunt to Out−, so battery negative is the (+) side.
* **Vo = 0.25 V + 50 × (5 mΩ × I) = 0.25 V + 0.25 V/A × I.** Zero current gives 0.25 V.
* The 0.25 V reference is why zero current does not read at the bottom of the ADC range: the LM358's
  own offset is up to a few millivolts, which becomes a few hundred millivolts after the gain, and
  without a positive reference a negative offset would hide the first amp or two. With it the firmware can
  measure the zero-current offset in either direction (`ZERO` command). R4 returns to Vref, so Vref must come from a
  **low-impedance** source compared with R4. With a single LM358 (both sections used) use a divider from the
  5 V rail: for example 2k from 5 V to the Vref node and 100 ohm from the node to ground (about 0.24 V,
  95 ohm source resistance), with 100 nF at the node. The exact value does not matter, `ZERO` measures it.
  If you have a spare op-amp section (for example an LM324), you can buffer a divider instead.

* Full scale is about (5 − 0.25) V / 0.25 V per A = 19 A. The shunt dissipates 0.5 W at 10 A: use a
  1 to 2 W Kelvin-connected shunt.
* Use 0.1 % resistors; the amplifier's common-mode error with them is on the order of 0.1 A at the
  worst operating point.
* ADC step 4.9 mV / 0.25 V per A = 19.5 mA, improved to about 5 mA by averaging.

### 2.3 Input voltage (PD3, AIN4)

```
 A ──── 100k ──┬──── 1k ── PD3 (+ 100 nF to GND, + clamp)
               22k
               │
             GND_in
```

* Ratio 22/122, so 5 V at the ADC corresponds to about 27.7 V at the input. ADC step 27 mV.

### 2.4 Resistor values and gains

Only the *ratios* matter, and each pair must be matched: R1 = R3 and R2 = R4. If you use other values,
change `GV_DEFAULT` and `GI_DEFAULT` in `config.h` (or just use the calibration commands).

| Amplifier | Resistors | Gain | Reads | Default in firmware |
|---|---|---|---|---|
| Output voltage | R1 = R3 = 100k, R2 = R4 = 18k (**used**) | 0.18 | 12 V battery = 2.16 V at PC4 | `GV_DEFAULT` 6944 |
| Output voltage | R1 = R3 = 100k, R2 = R4 = 20k | 0.20 | 12 V battery = 2.40 V | 6250 |
| Battery current | R1 = R3 = 1.8k, R2 = R4 = 100k (**used**) | 55.6 | 0.278 V per amp, full scale about 17 A | `GI_DEFAULT` 4500 |
| Battery current | R1 = R3 = 2k, R2 = R4 = 100k | 50 | 0.25 V per amp, full scale about 19 A | 5000 |

Formulas: `GV = 1250 / G_vout` (G_vout = R2/R1 of the voltage amp, for example 1250 / 0.18 = 6944) and
`GI = 250000 / G_iout` (G_iout = R2/R1 of the current amp, for example 250000 / 55.6 = 4500).
The zero point of the current amp is 0.25 V whatever the gain, so `IZERO_DEFAULT` does not change.

First checks with a meter, before trusting the firmware: with a 12 V battery connected and the converter off,
PC4 should be about 12 V x gain, PD2 about 0.25 V, and PD3 the panel voltage x 22/122.
If the EEPROM holds earlier defaults, type `DEFAULTS` once.

### 2.5 One LM358 for both amplifiers

* Section A (pins 1, 2, 3) and section B (pins 5, 6, 7) are the two amplifiers; pin 8 is V+, pin 4 is GND_in.
* Supply: rail A through 22 ohm, then 10 uF and 100 nF to GND_in at the chip, and a 30 V zener or TVS from
  the supply pin to GND_in (the LM358 absolute maximum is 32 V). The filter matters: the input rail carries
  the converter's switching ripple, which the LM358 rejects poorly at 250 kHz.
* The outputs can swing only to about 1.5 V below the supply, and the inputs should stay at least 1.5 V
  below it. That is fine from 8 V upward (the firmware's `VINMIN`); below about 6.5 V the amplifiers clip.
* Vref for the current amp comes from the divider described in 2.2.

---------------------------------------------------------------------------------------------------

## 3. Pins

| Pin | Function |
|---|---|
| PC6 (16) | PWM to the gate driver, TIM1_CH1. **Option byte AFR0 must be set** (it moves PC6 to TIM1_CH1) |
| PC4 (14) | AIN2: output voltage amplifier |
| PD2 (19) | AIN3: output current amplifier |
| PD3 (20) | AIN4: input voltage divider |
| PD5 (2) / PD6 (3) | UART TX / RX, 9600 baud |
| PD4 (1) | status LED |

If your chip also has AFR7 set, check the datasheet for the pins it moves; the three analog inputs
should be unaffected, but verify.

---------------------------------------------------------------------------------------------------

## 4. How the code works

### 4.1 Files

| File | Job |
|---|---|
| `main.c` | entry point and the TIM1 interrupt vector (SDCC needs the interrupt declared in this file) |
| `config.h` | build options and hardware constants |
| `app.c` | start-up and the main loop |
| `charger.c` | state machine, voltage and current limiters |
| `mppt.c` | perturb-and-observe tracker and the optional global sweep |
| `protect.c` | fault detection |
| `sense.c` | ADC frames to volts, amps and power; calibration |
| `adc.c` | ADC scheduling, run from the block interrupt |
| `pwm.c` | TIM1 PWM, dithering, the block interrupt |
| `safety.c` | independent watchdog and the PWM dead-man timer |
| `settings.c` | settings kept in the EEPROM |
| `commands.c` | serial commands and telemetry |
| `led.c`, `uart.c`, `timebase.c`, `eeprom.c`, `regs.h` | support |

### 4.2 The block interrupt (the heart of it)

TIM1 runs at 16 MHz with a period of `PWM_PERIOD` counts: 64 counts is 250 kHz. A repetition counter
makes it interrupt once every `BLOCK_PERIODS` (16) switching cycles, which is 64 µs at 250 kHz. Each
interrupt does three things:

1. **ADC:** it reads the conversion started in the previous block and starts the next one. 16 blocks make
   a **frame** of about 1 ms: current 8 samples, output voltage 4, input voltage 4.
2. **Duty:** it loads the duty for the next block (see dithering below).
3. **Protection:** the over-current check and the dead-man timer.

### 4.3 Duty cycle resolution and dithering

At 250 kHz the timer has only 64 duty steps (1.6 % each). On a stiff battery that is several amps of
current per step, far too coarse. With `USE_DITHER 1` the duty is kept with extra fractional bits (up
to 4, so 1024 steps). The interrupt alternates between two neighbouring timer values from block to block so that
the average is the fine duty; the "+1" blocks are spread out by bit-reversed counting so the ripple stays at
high frequency where the inductor filters it. The ADC samples cover exactly one dither pattern per
frame, so the dither averages out of the readings.

With `USE_DITHER 0` the duty has only the native steps; see section 9.

### 4.4 Measurements

`sense.c` turns the summed ADC samples of a frame into averages in 1/16 ADC steps, then:

```
volts = (average * gain) >> 12 - offset        gain = mV per 1/16 step * 4096
amps  = ((average - izero) * gi) >> 12
```

Default gains come from the circuit values in `config.h` (27.1 mV, 17.6 mA and 27.1 mV per ADC step for the resistors listed in section 2.4).
The calibration commands adjust them. Power is `vout * iout >> 10` (about milliwatts); it is only used
for comparisons.

### 4.5 Charger state machine (`charger.c`)

* **IDLE:** the converter is off. It starts when, for 2 seconds in a row: `ENABLE=1`, no latched fault,
  Vin ≥ VINMIN, Vin ≥ Vout + 1.5 V, Vout ≥ VBATMIN, Vout ≤ VABS + 0.3 V. The start duty is 0.9 × Vout /
  Vin(open circuit), which is just below conduction, and tracking climbs from there.
* **BULK:** MPPT tracking, limited by the voltage and current limits. BULK becomes ABS when the output
  voltage has been within 0.1 V of VABS for 5 seconds.
* **ABS:** holds VABS. Ends after ABSMIN minutes, or when the current has been below TAIL for 60 seconds.
* **FLOAT:** holds VFLOAT. Returns to BULK if the voltage drops more than 0.6 V below it for 30 seconds.
* **FAULT:** stopped; retries after 10 seconds. After 5 retries the fault latches until `CLEAR`. The retry
  count resets after 5 minutes of problem-free running.
* It stops (and retries after 10 s) if Vout falls below VBATMIN (no battery) or Vin falls below VINMIN
  or within 0.5 V of Vout for 1 second.

**Limiting.** The final duty is `min(MPPT request, duty limit)`:

* The *duty limit* drops at once when the output voltage is above its target or the current is above
  IMAX (proportionally to how far over), and creeps up one unit per 20 ms while both are comfortably
  below their limits.
* Before every upward MPPT step the code computes how much room is left before a limit and allows only
  half of it, so the tracker approaches a limit without overshooting.
* While a limit is binding, the tracker is held at that duty so it does not wind up, and it continues
  from there when the limit releases. STATUS and the telemetry show `V` or `I` for the limit in force.

### 4.6 MPPT (`mppt.c`)

Perturb and observe on the output power (the battery voltage is nearly constant, so this is the same as
maximising charge current, and the input current is not needed).

* Every 32 frames (about 33 ms) the average power is compared with the previous interval.
* If the power fell clearly (more than 0.1 %), or fell six times in a row, the direction reverses.
* The step starts at `MPPTSTEP` (per mille of duty); it doubles when the power changes by more than 6 %
  (fast change in light) up to four times the nominal, and halves after a reversal.
* Below about 1 W (no conduction yet) it only climbs, so noise cannot turn it around.
* It never sits on the duty limits.
* **Optional global sweep** (`USE_SWEEP 1`, `SWEEP=minutes`): scans the duty upward from just below
  conduction, averaging the power at each step (about 28 ms per step), and then jumps to the best
  point. This finds the best peak when part of the panel is shaded.

### 4.7 Protection layers

| Layer | Where | Reaction |
|---|---|---|
| Over-current | block interrupt | one of two consecutive current readings above 1.3 x IMAX + 1 A (at most about 19 A): output off within about 250 us (two samples of the current channel, 4 blocks) |
| Dead-man timer | block interrupt | main loop silent for 100 ms: output off |
| Over-voltage | main loop | Vout above VABS + 1.5 V for 3 frames: output off, fault |
| Limiters | main loop | duty limit reduced as above |
| Watchdog | hardware | resets the chip after about 0.5 s without the main loop |
| Output pin | hardware | PC6 is a push-pull output driven low whenever the timer output is off, and the gate driver input has a pull-down |

The current reading goes through the RC filter on the ADC pin, so the over-current trip also reacts with
that filter's delay (a few hundred microseconds).

### 4.8 Other

* Settings and calibration are one block in the EEPROM (`settings.c`), written when they change.
* Telemetry is printed every `TELE` seconds, for example
  `V=14.397 I=1.900 P=27 VIN=18.400 D=62.3% ABS V`
  (`P` in watts; the last letter is the limit in force).
* No `printf`: `uart.c` has its own small integer and fixed-point print routines.
* Status LED: one short flash every 3 s = idle, fast blinking = bulk, long blinks = absorption,
  one flash per second = float, three quick blinks = fault.

---------------------------------------------------------------------------------------------------

## 5. Settings and commands

Type `NAME=value` and Enter at 9600 baud. Voltages are in volts and currents in amps, and may have decimals.
Each command answers `OK` or `ERR`. Changing a limit restarts the converter (it stops for about 5 s).

| Command | Meaning | Range | Default |
|---|---|---|---|
| `VABS=` | absorption voltage | 5 to 30 V | 14.4 |
| `VFLOAT=` | float voltage | 5 to 30 V | 13.6 |
| `IMAX=` | battery current limit | 0.1 to 19 A | 10 |
| `VINMIN=` | lowest input voltage to run at | 5 to 30 V | 8 |
| `VBATMIN=` | below this no battery is assumed | 2 to 20 V | 6 |
| `TAIL=` | absorption ends below this current | 0.01 to 5 A | 0.5 |
| `ABSMIN=` | longest absorption, minutes | 1 to 1000 | 120 |
| `MPPTSTEP=` | tracker step, per mille of duty | 1 to 50 | 4 |
| `SWEEP=` | minutes between global sweeps (only with `USE_SWEEP 1`) | 0 to 255 | 0 |
| `TELE=` | seconds between telemetry lines, 0 = off | 0 to 255 | 2 |
| `ENABLE=` | 0 stops the converter, 1 lets it run | 0, 1 | 1 |
| `MANUAL=1` and `DUTY=` | fixed duty in per mille instead of tracking (limits stay active) | 0 to 1000 | off |
| `CALVOUT=`, `CALVIN=`, `CALI=` | calibration from meter readings (section 7) | | |
| `ZERO` | zero-current calibration (converter must be off) | | |
| `CLEAR` | clear faults | | |
| `DEFAULTS` | factory settings and calibration | | |
| `STATUS` | state, readings, every setting | | |

---------------------------------------------------------------------------------------------------

## 6. Build options (`config.h`)

Each option can also be given with `-D` on the compiler command line.

| Option | Meaning |
|---|---|
| `USE_DITHER` | 1 = fine duty by dithering (default), 0 = plain duty |
| `DITHER_BITS` | extra duty bits, 1 to 4 (4 gives 1024 steps) |
| `PWM_PERIOD` | timer counts per cycle: 64 = 250 kHz, 80 = 200 kHz, 53 = about 300 kHz |
| `BLOCK_PERIODS` | switching cycles per interrupt block (16) |
| `USE_SWEEP` | 1 includes the global sweep (needs about 0.5 KB more flash) |
| `DMAX_PERMILLE`, `DMIN_PERMILLE` | highest and lowest duty used |

Flash use with the default options is about 7.6 KB of the 8 KB (about 620 bytes free); with
`USE_SWEEP 1` about 8.1 KB (about 110 bytes free). RAM use is about 180 bytes plus the stack.

Select the **STM8S003F3** board in the app, otherwise the project builds for an Arduino and the `sim` /
`rim` instructions are rejected.

---------------------------------------------------------------------------------------------------

## 7. Calibration

Do this once with a meter you trust.

1. Converter off (`ENABLE=0`), no current in the battery lead: type `ZERO`. This stores the current
   amplifier's zero point.
2. With the battery connected, read its voltage with the meter and type `CALVOUT=<volts>`.
3. Read the panel voltage with the meter and type `CALVIN=<volts>`.
4. `ENABLE=1`. When at least 0.5 A is flowing, read the battery current with a meter in series
   (or a clamp meter) and type `CALI=<amps>`.
5. Check `STATUS`. The values are in the EEPROM and survive power loss.

---------------------------------------------------------------------------------------------------

## 8. Bring-up order

1. **Logic only:** power the STM8 board with nothing on the power stage. Check the serial port, `STATUS`,
   and that the amplifier outputs read the right voltages for known inputs.
2. **PWM:** check PC6 on a scope with `ENABLE=0` (it should stay low), then `MANUAL=1`, `DUTY=100` with a
   current-limited bench supply as the "panel" and a resistor as the load. Look at the switch node and the gate.
3. Compare the readings with your meter and calibrate (section 7).
4. Replace the resistor with a battery and use `IMAX` of 1 A first. Watch the telemetry and the
   current on a meter.
5. Connect a real panel, with a fuse in the battery lead.

---------------------------------------------------------------------------------------------------

## 9. Limitations and things to know

* The firmware has been tested only in simulation (quasi-static panel and battery models). Real inductor
  current, switching noise on the ADC lines and the real response of the battery need to be checked on a
  scope. If the ADC readings are noisy, add filtering on the ADC pins or change `PWM_PERIOD`.
* Without dithering (`USE_DITHER 0`) one duty step is about 1.6 %. On a stiff battery that is several amps
  per step, so the current limit hunts and may sit well below its set value (in the simulation a 4 A
  limit settled near 1 A). The voltage limit still holds on average. Keep dithering on unless you have a reason.
* Dithering adds a small current ripple at a few kHz. The inductor and the battery absorb it.
* The battery current reading is what the shunt in the negative lead carries (the output capacitor is on
  the inductor side of it).
* There is no temperature sensing and no temperature compensation of the charging voltages.
* There is no reverse-current protection beyond the diode in the power stage. A panel that can be at a lower
  voltage than the battery should not discharge it through the converter, but a series diode in the panel
  lead is worth considering if the panel's forward voltage could be below the battery voltage.
* The over-current hard limit cannot exceed what the ADC can read (about 19 A).
* The input-voltage dependent error correction of the current reading is not included.
