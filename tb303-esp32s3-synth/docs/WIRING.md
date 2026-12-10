# Wiring

All GPIO numbers below are the defaults in the `#define` block at the top of `tb303_engine/tb303_engine.ino`. Change them there if your wiring differs.

## Pin map

| Function | GPIO |
|---|---|
| PCM5102 BCK / LCK (word select) / DIN | 14 / 15 / 6 |
| LCD (ST7796S) SCK / MOSI / CS / DC / RST / backlight | 1 / 2 / 4 / 7 / 17 / 21 |
| Encoder A / B / push button | 10 / 16 / 18 |
| Pot multiplexer SIG / S0 / S1 / S2 / S3 | 5 / 8 / 9 / 11 / 12 |
| RUN button / RUN LED | 13 / 47 |
| ACCENT / SLIDE / TIE buttons | 39 / 40 / 41 |
| Step PREVIOUS / NEXT buttons | 42 / 38 |
| MIDI DIN input (H11L1 output) | 48 |

**Pins to avoid on an N16R8 board**

| GPIO | Why |
|---|---|
| 0, 3, 45, 46 | boot-strapping pins |
| 19, 20 | native USB |
| 26 to 32 | flash |
| 33 to 37 | octal PSRAM |
| 43, 44 | UART0, used by the USB-to-UART port (serial MIDI and uploads) |

One of GPIO 38 or 48 drives the on-board RGB LED on many boards. A button or MIDI input on that pin works, but the LED may flicker.

## PCM5102 DAC

| PCM5102 pin | Connects to |
|---|---|
| BCK | GPIO 14 |
| LCK (LRCK) | GPIO 15 |
| DIN | GPIO 6 |
| SCK | GND (the board generates its own clock) |
| FMT | GND |
| XSMT | 3.3 V (unmutes the output) |
| FLT, DEMP | GND |
| VIN | 3.3 V or 5 V, depending on your module |
| GND | GND |

Some modules have solder jumpers in place of some of these pins. Check yours.

## Pots through the CD74HC4067 multiplexer

| 4067 pin | Connects to |
|---|---|
| VCC | 3.3 V (never 5 V) |
| GND | GND |
| EN | GND |
| S0, S1, S2, S3 | GPIO 8, 9, 11, 12 |
| SIG (COM) | GPIO 5 |
| C0 to C11 | pot wipers (the centre pin) |

Wire each pot's outer pins to 3.3 V and GND. 10k linear pots work best. Swapping the outer pins reverses that pot's direction.

Mux channel *n* controls parameter *n*, in on-screen order:

| Channel | Parameter | Channel | Parameter |
|---|---|---|---|
| C0 | CUTOFF | C6 | WAVE |
| C1 | RESO | C7 | TEMPO |
| C2 | ENV MOD | C8 | ECHO MIX |
| C3 | DECAY | C9 | REPEAT |
| C4 | ACCENT | C10 | ECHO TIME |
| C5 | DRIVE | C11 | PING-PONG |

WAVE and PING-PONG are two-position, so a small toggle switch wired like a pot (outer pins to 3.3 V and GND, centre to the channel) works in place of a pot.

**Unwired channels:** a floating mux input reads random values and makes parameters jump. Either tie unused channels to GND or set `POT_MASK` in the sketch to only the channels you have wired. For example, pots on C0 to C5 only is `0x003F`.

If a pot reads noisy, add a 100 nF capacitor from SIG to GND close to the ESP32.

## Buttons and the RUN LED

Each button goes between its GPIO and GND. No resistor is needed, the internal pull-up is used.

For the RUN LED, wire GPIO 47 through a resistor to the LED and the LED to GND:

- **Bare 3 V LED:** use about 330 ohm, which gives roughly 4 mA.
- **Illuminated button rated 5 V or 12 V:** it needs a transistor, for example a 2N7000 or BC337, with the LED supply on 5 V or 12 V and GPIO 47 driving the transistor through about 1k. The code is the same either way.

The step PREVIOUS / NEXT buttons are optional. Set `BTN_STEP_PREV` or `BTN_STEP_NEXT` to `-1` in the sketch if you don't fit them.

## MIDI input (5-pin DIN)

This is the standard opto-isolated MIDI input, using an H11L1. It is receive-only.

| From | Through | To |
|---|---|---|
| DIN pin 4 | 220 ohm resistor | H11L1 pin 1 (LED anode) |
| DIN pin 5 | direct | H11L1 pin 2 (LED cathode) |
| 1N4148 diode | across pins 1 and 2, banded end on pin 1 | protects the LED |
| H11L1 pin 3 | | not connected |
| H11L1 pin 4 | direct | GND |
| H11L1 pin 5 (output) | direct | GPIO 48 |
| H11L1 pin 6 | direct | 3.3 V |
| 1k resistor | pull-up | between pin 5 and 3.3 V |
| 100 nF capacitor | decoupling | between pin 6 and pin 4, close to the chip |

DIN pin 2 (the shield) stays unconnected on an input. DIN pins 4 and 5 are the two either side of the centre pin. The H11L1 inverts, which suits a serial start bit, so its output goes straight to the receive pin. Check the pin numbering against your H11L1 datasheet before powering up.

Power the opto from **3.3 V** so the output never puts 5 V on the ESP32 pin. If the opto's LED is wired the wrong way round, nothing comes through, so swap the two wires on the DIN socket. If your own board's output idles low instead of high, set `MIDI_DIN_INVERT` to `1`.

## MIDI over USB (serial)

With **USB CDC On Boot: Disabled**, the sketch reads raw MIDI bytes from the USB-to-UART port at 115200 baud. On a PC, run a serial-to-MIDI bridge such as **Hairless MIDI<->Serial**, choose the board's COM port, and pick your MIDI input. Close the Arduino serial monitor first, because only one program can use the port.

For DIN MIDI keyboards, the DIN input gives tighter timing than USB serial, especially for MIDI clock.

## Power

The board is powered from either USB port. Keep the pots on the same 3.3 V as the mux, with short wires, and away from the LCD's SPI wires.
