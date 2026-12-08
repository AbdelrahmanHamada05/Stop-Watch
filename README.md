# ATmega32 Stop-Watch & Countdown Timer

A six-digit **HH:MM:SS** stopwatch/countdown prototype implemented in Embedded C for the ATmega32. The project uses Timer1 Compare Match A as a one-second time base, external interrupts for reset/pause/resume, push buttons for time setting, and multiplexed BCD seven-segment display outputs.

The AVR Eclipse target preferences specify an **ATmega32 at 16 MHz**.

---

## Features

- Count up in hours, minutes, and seconds.
- Count down from a manually configured time.
- Pause and resume using external interrupts.
- Reset the time to 00:00:00.
- Set hours, minutes, and seconds while paused.
- Switch between count-up and count-down while paused.
- Display HH:MM:SS using six multiplexed seven-segment digits.
- Activate the alarm output when a countdown reaches zero.

## Timer configuration

Timer1 runs in CTC mode with a 1024 prescaler:

```text
Timer clock  = 16,000,000 / 1024 = 15,625 Hz
OCR1A        = 15,624
Compare rate = 15,625 / (15,624 + 1) = 1 Hz
```

The Timer1 Compare A interrupt updates the time once per second. The source provides `F_CPU=16000000UL` as a fallback; the Eclipse AVR target preferences also specify 16 MHz.

## Controls and pin map

| Function | ATmega32 pin | Behavior |
|---|---|---|
| Reset | PD2 / INT0 | Active-low, falling-edge interrupt; clears HH:MM:SS |
| Pause | PD3 / INT1 | Rising-edge interrupt; stops Timer1 and enables time setting |
| Resume | PB2 / INT2 | Active-low, falling-edge interrupt; restarts Timer1 |
| Count direction toggle | PB7 | Active-low button; switches between count-up and count-down while paused |
| Increase hours | PB1 | Active-low button; wraps 23 → 00 |
| Decrease hours | PB0 | Active-low button; stops at 00 |
| Increase minutes | PB4 | Active-low button; wraps 59 → 00 |
| Decrease minutes | PB3 | Active-low button; stops at 00 |
| Increase seconds | PB6 | Active-low button; wraps 59 → 00 |
| Decrease seconds | PB5 | Active-low button; stops at 00 |
| Alarm output | PD0 | Asserted when countdown reaches 00:00:00 |
| Count-up mode state | PD4 | Internal output/state flag, initially high |
| Count-down mode state | PD5 | Internal output/state flag, initially low |
| Seven-segment digit selects | PA0–PA5 | Six digit-enable outputs |
| BCD digit data | PC0–PC3 | BCD nibble sent to the display decoder |

The INT1 pause input is configured as active-high and has no internal pull-up enabled; the circuit must provide a defined low level when the button is not pressed. The other listed buttons are configured as active-low inputs with internal pull-ups.

The display code assumes the digit-select polarity and BCD decoder wiring used by the Proteus simulation. Confirm the physical display type and decoder connections before using the pin map on hardware.

## Software organization

The application is contained in `Eclipse_WS/Stop_Watch/stopWatch.c`:

- Timer1 Compare A ISR maintains the time base.
- INT0 ISR resets the counters.
- INT1 ISR pauses the timer.
- INT2 ISR resumes the timer.
- The foreground loop handles time-setting buttons and refreshes the six-digit display.
- Shared time variables are declared `volatile`; display snapshots and time-field read-modify-write operations are protected from interrupt interleaving.

## Build and simulation

1. Import `Eclipse_WS/Stop_Watch` as an AVR Eclipse / Microchip Studio project.
2. Confirm **ATmega32** and **16 MHz** in the target configuration.
3. Build using the AVR-GCC toolchain.
4. Open `Proteus_Simulation/Mini_Project_2.pdsprj` and load the generated HEX file into the ATmega32.
5. Verify reset, pause, resume, mode-select, field-adjustment buttons, seven-segment polarity, and alarm output.

The current source changes have **not** been compiled or run in Proteus. Button debounce, alarm wiring, and the exact seven-segment decoder polarity still require verification.

## Repository hygiene

The repository includes older Eclipse workspace metadata and generated Debug output. A root `.gitignore` is included to prevent new workspace caches and build products from being added. Existing tracked files are not removed by ignore rules.

## Author

**Abdelrahman Hamada**  
Electronics & Communication Engineering — Cairo University
