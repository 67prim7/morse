# Morse-to-Text Converter

Firmware for a standalone device that lets you key in International Morse Code on a push-button and see the decoded text appear live on a 16x2 I2C LCD. Targets a Seeed Studio XIAO ESP32-C6 running ESP-IDF v5.5.1.

See `docs/specs.md` for the full external and internal specification, and `docs/hardware.md` for the wiring diagram. The firmware follows the author's own Abstract Job Architecture (AJA): `components/morse_domain/` holds the hardware-agnostic domain model (`MorseElementSequence`, `MorseDisplayBuffer`), `components/morse_application/{ports,routines,utils,defs,jobs}/` is hardware-agnostic C++20 (concepts + plain functions + three RTOS-task Jobs) built on top of it, `components/morse_esp32/` holds the ESP-IDF adapters, and `main/main.cpp` is the composition root that wires them together.

## Demonstration Video

Available on [Google Drive](https://drive.google.com/file/d/1EWlrhx4pFivhiRy4exG7Z72IZVqr4Laf/view?usp=sharing).

## Hardware

| ESP Pin     | Device                                                  | Pin                        |
| ----------- | ------------------------------------------------------- | -------------------------- |
| D1 (GPIO1)  | Key button                                              | one leg (other leg to GND) |
| D2 (GPIO2)  | Backspace button                                        | one leg (other leg to GND) |
| D3 (GPIO21) | Word-space button                                       | one leg (other leg to GND) |
| D6 (GPIO16) | LED (via series resistor)                               | anode                      |
| D4 (GPIO22) | PCF8574 I2C/LCD adapter                                 | SDA                        |
| D5 (GPIO23) | PCF8574 I2C/LCD adapter                                 | SCL                        |
| 3V3         | PCF8574 I2C/LCD adapter                                 | VCC                        |
| GND         | PCF8574 adapter, all 3 buttons' other legs, LED cathode | GND                        |

All buttons use the ESP32's internal pull-up, so a press reads as a falling edge. The LCD backpack is assumed to be a PCF8574AT at I2C address `0x3F`.

## Prerequisites

- ESP-IDF v5.5.1 installed and exported (this project was built against a local install at `~/esp/esp-idf`).
- A Seeed Studio XIAO ESP32-C6 connected over USB, wired per the table above.

## Building

```bash
. ~/esp/esp-idf/export.sh   # or wherever your ESP-IDF install lives
cd morse
idf.py set-target esp32c6   # only needed once, or after deleting build/
idf.py build
```

A successful build produces `build/morse.bin`.

## Flashing and running

```bash
idf.py -p /dev/ttyACM0 flash monitor
```

Replace `/dev/ttyACM0` with whatever serial port the board enumerates as (check with `ls /dev/ttyACM* /dev/ttyUSB*` or `idf.py -p PORT flash` will fail loudly if the port is wrong). `flash` writes the bootloader, partition table, and app image; `monitor` opens the serial console (exit with `Ctrl+]`). You can also run `idf.py flash` and `idf.py monitor` as separate steps.

On boot the LCD briefly shows "Morse Ready", then clears and the device is ready for input:

- **Key button**: hold briefly for a dot, longer for a dash (dash threshold is 300ms). Pausing 1000-4000ms after release commits the letter; pausing longer also inserts a word space.
- **Backspace button**: deletes the last character on screen.
- **Word-space button**: inserts a space immediately.
- **LED**: lit for the duration of each key press, as timing feedback.
- The top line shows the dot/dash sequence being keyed in right now; the bottom line shows the decoded text (scrolling once it fills), with a blinking underline cursor at the next write position.

## Project layout

```
components/
  morse_domain/
    inc/morse_domain/    # MorseElement, MorseElementSequence, MorseDisplayBuffer
    src/                 # their non-trivial method bodies
  morse_application/
    inc/morse_application/
      ports/      # C++20 concepts: DisplayPort, StrokeInputPort, WaitPort, MutexPort, AdapterFactory
      routines/   # render (the one Routine: display-side redraw helper)
      utils/      # is_dash (classify), LockGuard (RAII over MutexPort), not Routines
      defs/       # timing.hpp: dash threshold, letter/word gap, cursor blink, render interval
      jobs/       # MorseProcessingJob, CursorBlinkJob, DisplayRenderJob (3 RTOS tasks)
    src/
      utils/      # classify.cpp
  morse_esp32/
    inc/morse_esp32/
      adapter_factory.hpp  # Esp32AdapterFactory<config>: the AdapterFactory for this build
      adapters/
    src/adapters/ # display_adapter, stroke_input_adapter, wait_adapter, mutex_adapter
main/
  main.cpp      # composition root: I2C setup, adapter init, shared buffer/mutex, task start
docs/
  specs.md               # external + internal specification
  hardware.md            # wiring
```

## Notes

- This has been verified to compile, link, and flash (`idf.py build` / `idf.py flash`) to a physical XIAO ESP32-C6.
- If your editor's C/C++ extension reports unresolved ESP-IDF headers, point it at `build/compile_commands.json` (regenerated by every `idf.py build`) rather than relying on a generic include-path guess.
