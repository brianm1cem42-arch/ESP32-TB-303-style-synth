# TB-303 Style Synth for the ESP32-S3

A hardware acid-bass synthesizer and step sequencer in the spirit of the Roland TB-303 (and Propellerhead ReBirth), built on an ESP32-S3 with a PCM5102 DAC, a colour LCD, twelve pots, an encoder and a handful of buttons. The whole instrument is one Arduino sketch.

> **Status:** a working hobby project that is still growing. It was developed and tested on one specific build (see [Hardware](#hardware)). Expect to adjust pin numbers and settings for your own hardware, and use it at your own risk.

## Features

**Sound**
- One oscillator, saw or square, with band-limited (PolyBLEP) output
- Resonant 4-pole ladder filter with cutoff, resonance, envelope mod, decay and accent
- Slide (glide) and tie, as on the original
- Soft-clip drive
- Tempo-locked ping-pong echo with mix, repeat and time (1/16 to 1/2); the delay lines live in PSRAM

**Sequencer**
- 16 steps per pattern with note, accent, slide and tie
- 64 patterns in four banks (A01 to D16), each 1 to 16 steps long
- Pattern chain of 64 slots, each repeating 1 to 16 times, for building songs
- Pattern transpose
- Everything autosaves to flash

**Controls**
- 12 pots read through a CD74HC4067 analog multiplexer
- Rotary encoder for editing, 480x320 ST7796S LCD for the interface
- RUN button with an LED that flashes the beat
- Dedicated ACCENT, SLIDE and TIE buttons, and optional step left/right buttons

**MIDI**
- 5-pin DIN input (H11L1 opto-isolator) and MIDI over the USB serial port
- Notes, velocity accent (100+), legato slide and CCs for the sound controls
- MIDI clock sync with Start/Stop, with INT / EXT / AUTO clock modes
- Play notes from a MIDI keyboard straight into steps, or use the keyboard to transpose a pattern

## Hardware

Developed on:

| Part | Notes |
|---|---|
| ESP32-S3 dev board, N16R8 | 16 MB flash, 8 MB octal PSRAM |
| PCM5102 I2S DAC module | 3-wire I2S, no master clock needed |
| ST7796S SPI LCD, 480x320 | on its own SPI bus |
| Rotary encoder with push button | KY-040 type |
| CD74HC4067 16-channel mux module | reads up to 12 pots |
| 12 x 10k linear pots | |
| Push buttons | RUN (with LED), ACCENT, SLIDE, TIE, plus optional step previous / next |
| H11L1 opto-isolator, 5-pin DIN socket, 220 ohm, 1k, 1N4148, 100 nF | for MIDI in |

Pin numbers, wiring and the MIDI input circuit are in [docs/WIRING.md](docs/WIRING.md). Every pin is a `#define` at the top of the sketch, so you can move any of them.

## Getting started

1. Install the **Arduino IDE** and add **ESP32 board support** (the sketch is written for **arduino-esp32 core 2.x**, which uses the older `driver/i2s.h` API).
2. Install the **LovyanGFX** library (Library Manager).
3. Open `tb303_engine/tb303_engine.ino`.
4. Select **Tools > Board > ESP32S3 Dev Module** and set:

   | Setting | Value |
   |---|---|
   | PSRAM | OPI PSRAM |
   | Flash Size | 16MB (128Mb) |
   | Flash Mode | QIO 80MHz |
   | Partition Scheme | any 16MB scheme, e.g. "16M Flash (3MB APP/9.9MB FATFS)" |
   | USB CDC On Boot | Disabled (serial MIDI then uses the USB-to-UART port) |

5. Check the pin `#define`s at the top of the sketch against your wiring, then upload.

The unit starts playing the stored pattern as soon as it powers up. See the [User Guide](docs/USER_GUIDE.md) for how to program patterns, build chains and use MIDI.

## Documentation

- [docs/USER_GUIDE.md](docs/USER_GUIDE.md): how to play, program and sync the unit
- [docs/WIRING.md](docs/WIRING.md): pin map, wiring and the MIDI input circuit

## Repository layout

```
tb303-esp32s3-synth/
  tb303_engine/
    tb303_engine.ino    the whole firmware
  docs/
    USER_GUIDE.md
    WIRING.md
  README.md
  LICENSE
```

The sketch folder name must match the `.ino` file name for the Arduino IDE.

## Limitations

- Mono voice, as on the original.
- Written for arduino-esp32 core 2.x. It has not been tested on core 3.x, where the I2S driver API changed.
- Sound settings (the pots) are read at power-up and are not stored. Patterns, chains and the clock mode are stored.
- Pattern autosave writes to flash only while the sequencer is stopped and silent, to avoid audio glitches.
- MIDI clock timing is read about once a millisecond, so steps can be off by up to about 1 ms from the master clock.

## Contributing

Issues and pull requests are welcome. If you change pins or add hardware support, please keep the `#define` block at the top of the sketch the single place where hardware is configured.

## License

MIT, see [LICENSE](LICENSE). Remember to put your own name in the copyright line.

The sketch depends on the Arduino-ESP32 core and the LovyanGFX library, which have their own licenses.

## Credits

Inspired by the Roland TB-303 and Propellerhead ReBirth. Developed with the help of Claude (Anthropic). Edit or remove this line as you see fit.
