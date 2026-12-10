/*
  TB-303 style synth engine - ESP32-S3 + PCM5102 DAC
  Works with arduino-esp32 core 2.x (legacy I2S driver)

  Arduino IDE tools settings:
    Board:           ESP32S3 Dev Module
    USB CDC On Boot: Enabled   (so Serial goes over the USB port)
    PSRAM:           OPI PSRAM (N16R8 = octal PSRAM; echo buffers live there)
    Flash Size:      16MB (128Mb), Flash Mode: QIO 80MHz
    Partition:       any 16MB scheme (e.g. "16M Flash (3MB APP/9.9MB FATFS)")
  Note: with OPI PSRAM, GPIO 33-37 are used internally. Don't use them.
  Echo CCs: 91 mix | 92 repeat | 93 time (0-127 -> 1/16..1/2) | 94 ping-pong

  Pots (CD74HC4067 module):
    VCC -> 3.3V, GND -> GND, EN -> GND
    S0..S3 -> GPIO 8, 9, 11, 12      SIG -> GPIO 5
    Pot wipers -> C0..C11 (channel n = parameter n, on-screen order)
    Pot outer legs -> 3.3V and GND (10k linear recommended)
    For WAVE / PING-PONG use a pot or a toggle switch wired the same way.

  RUN button + beat LED:
    Button  : GPIO 13 -> button -> GND            (internal pull-up, press = start / stop)
    LED     : GPIO 47 -> 330 ohm -> LED anode, LED cathode -> GND
              (a 12V or 5V illuminated button needs a transistor, see notes)
    The LED flashes on every quarter-note beat while playing, longer on the first beat of a pattern.

  5-pin DIN MIDI in (H11L1 opto-isolator), receive only:
    DIN pin 4 -> 220 ohm -> H11L1 pin 1 (LED anode)
    DIN pin 5 -> H11L1 pin 2 (LED cathode)
    1N4148 across pins 1-2 (band / cathode end on pin 1), DIN pin 2 not connected
    H11L1 pin 6 -> 3.3V (+ 100 nF to GND), pin 4 -> GND, pin 3 not connected
    H11L1 pin 5 (output) -> GPIO 48, and a 1k pull-up from pin 5 to 3.3V
    All MIDI channels are accepted. USB serial MIDI keeps working alongside it.

  MIDI clock sync (from the DIN input, or USB serial). Choose the behaviour with the CLOCK field on the
  sequencer page (saved with the patterns):
    INT  : ignore incoming clock, start and stop; always use the TEMPO pot.
    EXT  : follow incoming clock only. When the clock stops (or MIDI Stop arrives) the unit stops and stays
           stopped. A master that sends only clock, with no Start / Stop messages, starts the unit when its
           clock begins.
    AUTO : follow clock while it is there; if it disappears, carry on with the internal clock at the last
           synced tempo until the TEMPO pot is moved.
  It locks after half a beat and shows EXT on the screen. Steps are driven straight from the clock pulses.
  MIDI Start restarts from step 1, Stop stops (Continue acts like Start). The RUN button always works.
  While locked the TEMPO pot is ignored.
  Set MIDI_CLOCK_SYNC to 0 to ignore clock messages entirely.

  MIDI keyboard as an editor (once the sequencer page has been opened):
    A step field selected (NOTE / ACC / SLD / TIE): a note played on the keyboard is written to the selected step
                       and the cursor moves to the next step. A hard press (velocity 100+) also sets ACCENT.
                       The label ST turns green while this is active.
    TRN field selected: the key played sets the pattern's transposition: MIDI_TRANSPOSE_ZERO (60, middle C,
                       "C3" on many keyboards) = the key it had when you entered the field, each semitone up or down
                       moves the pattern the same amount. Leaving the field keeps the new key.
    Any other field selected: the keyboard plays the synth as usual.
    The keyboard keeps its job when you turn a pot (the display flips to the sound page). A tag beside the
    title shows it: KB STEP, or TRN +n for transpose.
    Set MIDI_KEYBOARD_EDIT to 0 to switch this off.

  Step-edit buttons (each between its GPIO and GND, no resistor needed):
    GPIO 39 = ACCENT, GPIO 40 = SLIDE, GPIO 41 = TIE   (press toggles it on the selected step)
    Step buttons: GPIO 42 = previous, GPIO 38 = next (set either to -1 if not fitted).
              They move between steps, or between chain slots when the SLOT or REPS field is selected.
              Hold one down to keep moving.
    The first press after using the pots only opens the sequencer page; the next presses toggle.

  Step sequencer (encoder):
    First touch of the encoder opens the sequencer page; moving any pot returns to the sound page.
    Turn            : edit the selected field of the selected step
                      (NOTE: pitch, turn fast = octaves, below the lowest note = REST; ACC / SLD: on/off)
    Short press     : next field (NOTE -> ACC -> SLD)
    Hold + turn     : move to the previous / next step
    (Start / stop is the dedicated RUN button, not the encoder.)
  Patterns and chain (sequencer page; short press cycles the fields):
    NOTE / ACC / SLD / TIE : edit the selected step (hold + turn moves between the 16 steps).
                       ACC / SLD / TIE are skipped when cycling if they have their own button.
                       TIE sustains the previous note through this step: no retrigger, same pitch.
                       (SLD glides to the next note's pitch; TIE holds the same pitch for longer.)
    PAT              : turn to pick one of 64 patterns, A01 to D16 (turn fast = jump a whole bank).
                       In PATT mode it also plays next, at the end of the loop.
                       Hold + turn copies this pattern (and its length) into the next/previous pattern if that is empty.
    LEN              : steps this pattern plays before it loops, 1 to 16 (steps beyond it are dimmed).
    MODE             : PATT = loop one pattern, CHAIN = follow the chain.
    TRN              : transpose the whole pattern: 1 semitone per click, turn fast = an octave.
                       Shows the total so far (e.g. TRN +5). Refuses to move if any note would leave C1-C7.
                       Tip: PAT + hold/turn copies a pattern into an empty slot, then TRN changes its key.
    SLOT (CHAIN)     : hold + turn picks one of 64 slots (16 shown at a time); turn sets the pattern in it
                       (below A01 = empty slot). The chain plays the slots in order, stops at the first
                       empty slot, then loops.
    REPS             : how many times the selected slot plays before moving on, 1 to 16 (shown as x2, x4 ...).
  Patterns, lengths, chain, repeats and mode autosave to flash ~2 s after your last edit (only while stopped and silent).
  MIDI arrives as raw MIDI bytes over the USB serial port.
  On the PC run "Hairless MIDI<->Serial", pick the ESP32's COM port,
  set baud 115200, and pick your MIDI input (keyboard / loopMIDI / DAW).
  Close the Arduino Serial Monitor first (only one program can use the port).

  PCM5102 wiring:
    BCK  -> GPIO 14
    LCK  -> GPIO 15  (LRCK / WS)
    DIN  -> GPIO 6
    SCK  -> GND
    FMT  -> GND
    XSMT -> 3.3V
    FLT, DEMP -> GND
    VIN  -> 3.3V or 5V (depends on module), GND -> GND

  MIDI:
    Notes      : mono, last-note priority
    Overlapping notes (legato) = SLIDE (glide, envelope not retriggered)
    Velocity >= 100 = ACCENT
    CC 74 cutoff | CC 71 resonance | CC 12 env mod | CC 75 decay
    CC 73 accent amount | CC 15 drive | CC 14 waveform (>=64 = square)
    CC 123 all notes off

  A demo 16-step pattern plays at boot until the first MIDI note arrives.
*/

#include "driver/i2s.h"
#include <LovyanGFX.hpp>
#include <Preferences.h>

// ---------------- Config ----------------
#define PIN_BCK   14
#define PIN_WS    15
#define PIN_DOUT  6

#define FS        44100.0f
#define BLOCK     64          // samples per audio block

#define DEMO_SEQ  1       // keep at 1: this is now the step sequencer (pattern editing needs it)
#define DEMO_BPM  128

// Encoder
#define ENC_A       10
#define ENC_B       16
#define ENC_BTN     18
#define ENC_STEPS   4     // transitions per detent (4 for most KY-040, 2 for some)
#define ENC_REVERSE 0     // set 1 if rotation feels backwards

// ST7796S on its own SPI bus (SPI3)
#define LCD_SCK      1
#define LCD_MOSI     2
#define LCD_CS       4
#define LCD_DC       7
#define LCD_RST      17
#define LCD_BL       21   // backlight pin, or -1 if wired to 3V3
#define LCD_SPI_MHZ  80
#define LCD_ROTATION 3
#define LCD_INVERT   0
#define LCD_BGR      0

// Pots via CD74HC4067 16-channel analog multiplexer
#define MUX_SIG   5      // ADC1_CH4: the mux common (SIG / COM) pin
#define MUX_S0    8
#define MUX_S1    9
#define MUX_S2    11
#define MUX_S3    12
// Mux channel n controls parameter n, in on-screen order:
//  0 CUTOFF  1 RESO  2 ENV MOD  3 DECAY  4 ACCENT  5 DRIVE
//  6 WAVE    7 TEMPO 8 ECHO MIX 9 REPEAT 10 ECHO TIME 11 PING-PONG
#define POT_MASK  0x0FFF // bit n set = a pot (or switch) is wired to channel n. Leave unwired channels as 0.
#define POT_LO    80     // ADC counts treated as 0%
#define POT_HI    3900   // ADC counts treated as 100% (ESP32 ADC saturates a little below 3.3V)
#define POT_SETTLE_US   2500   // wait after switching mux channel before reading (microseconds)
#define POT_OVERSAMPLE  16     // ADC readings averaged per channel

// Dedicated RUN (start / stop) button with an LED that flashes the beat
#define BTN_RUN      13   // button between this pin and GND (internal pull-up is used)
#define LED_RUN      47   // LED (through a resistor, see notes) - flashes on every beat while playing
#define LED_IDLE_ON  0    // 1 = LED stays lit while stopped, 0 = off while stopped
#define LED_BEAT_MS  60   // flash length on each beat (ms)
#define LED_BAR_MS   150  // longer flash on the first beat of a pattern (ms)

// Dedicated step-edit buttons (each between its pin and GND, internal pull-up). -1 = not fitted.
#define BTN_ACC        39   // toggle ACCENT on the selected step
#define BTN_SLIDE      40   // toggle SLIDE on the selected step
#define BTN_TIE        41   // toggle TIE on the selected step
#define BTN_STEP_PREV  42   // previous step, or previous chain slot (-1 = not fitted)
#define BTN_STEP_NEXT  38   // next step, or next chain slot     (-1 = not fitted)
#define CYCLE_SKIP_BUTTON_FIELDS 1   // 1 = short press skips ACC/SLD/TIE fields that have their own button

// 5-pin DIN MIDI input through an H11L1 opto-isolator (set -1 if not fitted)
#define MIDI_DIN_RX    48   // H11L1 pin 5 goes here. Works alongside the USB serial MIDI.
#define MIDI_DIN_INVERT 0   // set 1 only if your board's output idles LOW instead of HIGH
#define MIDI_CLOCK_SYNC 1   // 1 = follow incoming MIDI clock / start / stop, 0 = always use the TEMPO pot
#define MIDI_KEYBOARD_EDIT  1    // 1 = keyboard notes edit the pattern while a step field or TRN is selected on the sequencer page
#define MIDI_STEP_ADVANCE   1    // 1 = after a keyboard note is entered, move on to the next step
#define MIDI_TRANSPOSE_ZERO 60   // keyboard note meaning "no transposition" (MIDI 60 = middle C, called C3 on many keyboards)


// ---------------- Events from MIDI -> audio task ----------------
// Sequencer step. Defined up here (before any function) because the Arduino IDE
// auto-generates prototypes near the top, and some functions take a Step parameter.
#define F_ACC   1
#define F_SLIDE 2
#define F_TIE   4       // tie: sustain the previous note through this step (no retrigger)
struct Step { int8_t note; uint8_t flags; };

// State for one MIDI byte stream (USB serial and DIN each get their own)
struct MidiParser { uint8_t status; uint8_t d1; int need; int have; };

struct Ev { uint8_t type, a, b; };
enum { EV_ON, EV_OFF, EV_ALLOFF, EV_PREVIEW, EV_CLK_STEP, EV_CLK_START, EV_CLK_STOP };
QueueHandle_t evq;

// Keyboard notes that go to the pattern editor instead of the synth (see midiEditPoll)
struct MidiEdit { uint8_t note, vel; };
QueueHandle_t editQ = NULL;
static volatile uint8_t midiEditMode = 0;   // 0 = keyboard plays the synth, 1 = keyboard enters steps, 2 = keyboard transposes

// ---------------- Parameters (0..1), written by loop(), read by audio ----------------
volatile float pCutoff = 0.45f;
volatile float pReso   = 0.60f;
volatile float pEnvMod = 0.60f;
volatile float pDecay  = 0.35f;
volatile float pAccent = 0.60f;
volatile float pDrive  = 0.25f;
volatile bool  pSquare = false;

// Echo
volatile float pEchoMix  = 0.30f;   // dry/wet
volatile float pRepeat   = 0.40f;   // feedback
volatile int   pEchoTime = 2;       // 0..5 -> 1/16, 1/8, 3/16, 1/4, 3/8, 1/2
volatile bool  pPing     = true;    // ping-pong stereo

// ---------------- Voice state (audio task only) ----------------
static float phase = 0, curFreq = 110, targetFreq = 110;
static float filtEnv = 0, ampEnv = 0;
static volatile bool gate = false, slideOn = false, accentOn = false;

// Shared with the UI task (display only)
static volatile int   uiNote  = -1;     // last triggered MIDI note
static volatile int   uiStep  = -1;     // current demo step, -1 = none
static volatile int   uiPlayPat = 0;    // pattern the sequencer is playing
static volatile int   uiChainPos = -1;   // chain slot playing, -1 = not chaining
static volatile uint32_t uiBeat = 0;         // counts quarter-note beats while playing
static volatile bool     uiBeatBar = false;   // true when that beat is the first of a pattern
static volatile float uiLevel = 0;      // output peak per block
static volatile bool  midiMode = false; // true once a MIDI note has been received
volatile float bpm = DEMO_BPM;                 // current tempo: the TEMPO pot, or measured from MIDI clock
static volatile bool extSync = false;          // true while locked to incoming MIDI clock

// Where tempo and start/stop come from. Chosen with the CLOCK field on the sequencer page, saved with the patterns.
//   CLK_INT : ignore incoming MIDI clock, always use the TEMPO pot
//   CLK_EXT : follow incoming clock only; when it stops the unit stops and stays stopped
//   CLK_AUTO: follow clock while it is there; if it vanishes carry on with the internal clock
enum { CLK_INT, CLK_EXT, CLK_AUTO };
static volatile uint8_t clockMode = CLK_AUTO;

static float s1 = 0, s2 = 0, s3 = 0, s4 = 0, prevIn = 0;
static float decayCoef, atkCoef, relCoef, glideCoef;

static uint8_t held[8];
static int nHeld = 0;

// ---------------- Helpers ----------------
static inline float fastTanh(float x) {
  if (x > 3.0f) return 1.0f;
  if (x < -3.0f) return -1.0f;
  float x2 = x * x;
  return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline float polyBlep(float t, float dt) {
  if (t < dt) {
    t /= dt;
    return t + t - t * t - 1.0f;
  } else if (t > 1.0f - dt) {
    t = (t - 1.0f) / dt;
    return t * t + t + t + 1.0f;
  }
  return 0.0f;
}

static inline float midiToHz(int n) {
  return 440.0f * exp2f((n - 69) / 12.0f);
}

// ---------------- Voice control ----------------
void trigger(uint8_t note, bool accent) {
  bool legato = gate;               // gate already high -> slide, no retrigger
  targetFreq = midiToHz(note);
  slideOn = legato;
  accentOn = accent;
  if (!legato) {
    curFreq = targetFreq;
    filtEnv = 1.0f;
  }
  gate = true;
  uiNote = note;
}

void updateCoefs() {
  float t = accentOn ? 0.20f : (0.20f + pDecay * 1.8f);   // filter decay seconds
  decayCoef = expf(-1.0f / (t * FS));
}

// ---------------- Demo sequencer ----------------
#if DEMO_SEQ
#define NPAT       64      // patterns in the bank (4 banks, A to D, of 16 each)
#define CHAIN_LEN  64      // slots in the pattern chain
#define CH_EMPTY   255     // empty chain slot: the first empty slot ends the chain
#define MAX_REPEAT 16      // most passes one chain slot can repeat

// Pattern bank. Pattern A01 starts as the demo line; the others are filled with rests in patInitDefaults().
Step bank[NPAT][16] = {
  {
    {45, 0}, {45, 0}, {57, F_ACC}, {-1, 0}, {45, 0}, {48, F_SLIDE}, {50, 0}, {-1, 0},
    {45, 0}, {45, F_ACC}, {57, 0}, {45, 0}, {-1, 0}, {43, F_SLIDE}, {45, F_ACC}, {48, 0}
  }
};
uint8_t patLen[NPAT];                 // steps each pattern plays before it loops, 1..16
uint8_t chain[CHAIN_LEN];             // pattern numbers 0..NPAT-1, CH_EMPTY = unused slot
uint8_t chainRep[CHAIN_LEN];          // passes each chain slot plays before moving on, 1..MAX_REPEAT
volatile bool    chainMode = false;   // false = loop one pattern, true = follow the chain
volatile uint8_t queuedPat = 0;       // pattern to play next in pattern mode (switches at the end of a pass)

void patInitDefaults() {
  for (int p = 0; p < NPAT; p++) {
    patLen[p] = 16;
    if (p == 0) continue;                                  // A01 keeps the demo line
    for (int s = 0; s < 16; s++) { bank[p][s].note = -1; bank[p][s].flags = 0; }
  }
  memset(chain, CH_EMPTY, sizeof(chain));
  for (int k = 0; k < CHAIN_LEN; k++) chainRep[k] = 1;
}

volatile bool demoRun = true;
static bool demoWasRun = false;
static int stepIdx = 0, stepCountdown = 0, gateTimer = 0;
static bool curSlide = false;
static int previewCount = 0;          // samples left of an edit-audition note (only used while stopped)
static uint8_t playPat = 0;           // pattern playing right now
static int chainPos = 0;              // chain slot playing right now
static int chainPassesLeft = 1;       // passes still to play of the current chain slot (including this one)
static bool lastChainActive = false;
static bool lastExt = false;          // were we locked to MIDI clock on the previous sample?
static int  extPending = 0;           // clock-driven steps waiting to be played
static bool extStartWait = false;     // MIDI Start received: waiting for the first clock pulse
static int  extWaitLeft = 0;          // samples left to wait before giving up and using the internal clock

void demoTick() {
  if (previewCount > 0 && --previewCount == 0 && !demoRun) gate = false;
  if (!demoRun) {
    if (demoWasRun) { demoWasRun = false; gate = false; uiStep = -1; uiChainPos = -1; extPending = 0; }
    return;
  }
  if (!demoWasRun) {                  // (re)start from the top
    demoWasRun = true;
    stepCountdown = 0;
    lastExt = extSync;                // so a restart is never mistaken for a clock gain/loss
    stepIdx = 0;
    chainPos = 0;
    bool chainActive = chainMode && chain[0] != CH_EMPTY;
    playPat = chainActive ? chain[0] : queuedPat;
    if (playPat >= NPAT) playPat = 0;
    chainPassesLeft = chainActive ? chainRep[0] : 1;
    if (chainPassesLeft < 1) chainPassesLeft = 1;
    lastChainActive = chainActive;
  }
  // Where do steps come from? Locked to MIDI clock: every 6th clock pulse. Otherwise: the internal timer.
  bool ext = extSync;
  if (ext != lastExt) {               // lock gained or lost
    lastExt = ext;
    if (!ext) {                       // clock vanished: carry on at the last tempo, one step later
      extPending = 0;
      stepCountdown = (int)(FS * 15.0f / (float)bpm);
    }
  }
  bool doStep;
  if (ext) {
    doStep = (extPending > 0);
    if (doStep) extPending--;
  } else if (extStartWait) {          // Start received: hold off until its first clock pulse
    doStep = false;
    if (--extWaitLeft <= 0) { extStartWait = false; stepCountdown = 0; }   // no clock came: use the internal timer
  } else {
    doStep = (stepCountdown <= 0);
  }
  if (doStep) {
    extStartWait = false;
    int stepLen = (int)(FS * 15.0f / (float)bpm);   // 16th note in samples
    stepCountdown = stepLen;
    gateTimer = (int)(stepLen * 0.55f);
    const Step &s = bank[playPat][stepIdx];
    int plen = patLen[playPat];                     // this pattern's length
    if (plen < 1 || plen > 16) plen = 16;
    uiStep = stepIdx;
    if ((stepIdx & 3) == 0) { uiBeatBar = (stepIdx == 0); uiBeat = uiBeat + 1; }   // quarter-note beat
    uiPlayPat = playPat;
    uiChainPos = lastChainActive ? chainPos : -1;
    if (s.flags & F_TIE) {
      // TIE: the previous note simply carries on - no new trigger, gate and envelope untouched.
      // (If the previous step was a rest the gate is already closed, so a tie there is silent.)
    } else if (s.note < 0) {
      gate = false;
    } else {
      trigger(s.note, s.flags & F_ACC);
    }
    // Keep the gate open for the whole step if this step slides, or if the NEXT step is a tie
    bool nextTie = (stepIdx < plen - 1) && (bank[playPat][stepIdx + 1].flags & F_TIE);
    curSlide = (s.flags & F_SLIDE) || nextTie;
    stepIdx++;
    if (stepIdx >= plen) stepIdx = 0;
    if (stepIdx == 0) {               // that was the last step: decide what plays on the next pass
      bool chainActive = chainMode && chain[0] != CH_EMPTY;
      if (chainActive) {
        if (!lastChainActive) { chainPos = -1; chainPassesLeft = 0; }   // chain mode just switched on: start at slot 1
        if (chainPassesLeft > 1) {
          chainPassesLeft--;                                          // repeat the same slot
        } else {
          int np = chainPos + 1;
          if (np >= CHAIN_LEN || chain[np] == CH_EMPTY) np = 0;       // end of chain: loop back
          chainPos = np;
          playPat = chain[np];
          int r = chainRep[np];
          if (r < 1) r = 1;
          if (r > MAX_REPEAT) r = MAX_REPEAT;
          chainPassesLeft = r;
        }
      } else {
        playPat = queuedPat;
      }
      if (playPat >= NPAT) playPat = 0;
      lastChainActive = chainActive;
    }
  }
  stepCountdown--;
  if (gateTimer > 0 && --gateTimer == 0 && !curSlide) gate = false;
}
#endif

// ---------------- MIDI event handling (audio task) ----------------
void handleEvents() {
  Ev e;
  while (xQueueReceive(evq, &e, 0) == pdTRUE) {
#if DEMO_SEQ
    if (e.type == EV_ON) {
      midiMode = true;
      if (demoRun) { demoRun = false; demoWasRun = false; uiStep = -1; gate = false; nHeld = 0; }
    }
#endif
    if (e.type == EV_ON) {
      if (nHeld < 8) held[nHeld++] = e.a;
      else { for (int i = 0; i < 7; i++) held[i] = held[i + 1]; held[7] = e.a; }
      trigger(e.a, e.b >= 100);
    } else if (e.type == EV_OFF) {
      bool wasTop = (nHeld > 0 && held[nHeld - 1] == e.a);
      for (int i = 0; i < nHeld; i++) {
        if (held[i] == e.a) {
          for (int j = i; j < nHeld - 1; j++) held[j] = held[j + 1];
          nHeld--;
          break;
        }
      }
      if (nHeld == 0) gate = false;
      else if (wasTop) trigger(held[nHeld - 1], accentOn);   // glide back to previous held note
    } else if (e.type == EV_ALLOFF) {
      nHeld = 0;
      gate = false;
    } else if (e.type == EV_CLK_STEP) {
#if DEMO_SEQ
      if (demoRun) extPending++;                   // a 16th-note step is due (every 6th clock pulse)
#endif
    } else if (e.type == EV_CLK_START) {
#if DEMO_SEQ
      demoRun = true;                              // MIDI Start: restart from the top, on the next clock pulse
      midiMode = false;
      demoWasRun = false;
      extPending = 0;
      extStartWait = true;
      extWaitLeft = (int)(FS * 0.25f);
#endif
    } else if (e.type == EV_CLK_STOP) {
#if DEMO_SEQ
      demoRun = false;                             // MIDI Stop
      extStartWait = false;
#endif
    } else if (e.type == EV_PREVIEW) {
#if DEMO_SEQ
      if (!demoRun) {                       // audition a step's note while editing (sequencer stopped)
        nHeld = 0;
        gate = false;                       // force a clean retrigger
        trigger(e.a, e.b != 0);
        previewCount = (int)(FS * 0.20f);   // note lasts 200 ms
      }
#endif
    }
  }
}

// ---------------- DSP ----------------
float renderSample() {
  // pitch (glide only when sliding)
  curFreq += (targetFreq - curFreq) * (slideOn ? glideCoef : 1.0f);
  float dt = curFreq / FS;
  phase += dt;
  if (phase >= 1.0f) phase -= 1.0f;

  // oscillator (PolyBLEP anti-aliased)
  float osc;
  if (pSquare) {
    osc = phase < 0.5f ? 1.0f : -1.0f;
    osc += polyBlep(phase, dt);
    float p2 = phase + 0.5f;
    if (p2 >= 1.0f) p2 -= 1.0f;
    osc -= polyBlep(p2, dt);
  } else {
    osc = 2.0f * phase - 1.0f - polyBlep(phase, dt);
  }

  // envelopes
  filtEnv *= decayCoef;
  ampEnv += ((gate ? 1.0f : 0.0f) - ampEnv) * (gate ? atkCoef : relCoef);

  // cutoff: base + env sweep, in octaves
  float envAmt = pEnvMod * 5.0f * (accentOn ? (1.0f + pAccent * 0.6f) : 1.0f);
  float fc = 50.0f * exp2f(pCutoff * 7.0f + envAmt * filtEnv);
  if (fc > 16000.0f) fc = 16000.0f;
  float g = 1.0f - expf(-6.2831853f * fc / (FS * 2.0f));   // 2x oversampled
  float k = pReso * 4.0f;

  // 4-pole ladder, 2x oversampled
  float y = 0;
  for (int i = 0; i < 2; i++) {
    float in = (i == 0) ? 0.5f * (osc + prevIn) : osc;
    float x = fastTanh(in - k * s4);
    s1 += g * (x - s1);
    s2 += g * (s1 - s2);
    s3 += g * (s2 - s3);
    s4 += g * (s3 - s4);
    y += s4;
  }
  prevIn = osc;
  y *= 0.5f * (1.0f + 0.5f * k);   // partial resonance gain compensation

  // amp, accent boost, soft-clip drive
  float out = y * ampEnv * (accentOn ? (1.0f + pAccent * 0.4f) : 1.0f);
  out = fastTanh(out * (1.0f + pDrive * 6.0f)) * 0.7f;
  return out;
}

// ---------------- Tempo-locked ping-pong echo (delay lines live in PSRAM) ----------------
#define ECHO_LEN  131072                 // samples per channel (~2.97 s), power of 2
#define ECHO_MASK (ECHO_LEN - 1)
static float *echoL = NULL, *echoR = NULL;   // allocated in setup() from PSRAM, NULL = echo disabled
static uint32_t echoW = 0;
static float echoDelayTarget = 1, echoDelayCur = 0;
static float echoLpL = 0, echoLpR = 0;
static float echoDry = 1, echoWet = 0, echoFb = 0;
static bool  echoPing = true;
static const uint8_t echoUnits[6] = { 1, 2, 3, 4, 6, 8 };                    // length in 16th notes
static const char *echoNames[6]   = { "1/16", "1/8", "3/16", "1/4", "3/8", "1/2" };

// Called once per audio block: turns UI parameters into DSP values
void updateEcho() {
  float mix = pEchoMix;
  echoDry  = fminf(1.0f, 2.0f * (1.0f - mix));    // DJ-style crossfade: both full at 50%
  echoWet  = fminf(1.0f, 2.0f * mix);
  echoFb   = pRepeat * 0.9f;
  echoPing = pPing;
  int idx = pEchoTime;
  if (idx < 0) idx = 0;
  if (idx > 5) idx = 5;
  float stepLenSamples = FS * 15.0f / (float)bpm;  // one 16th note
  float d = echoUnits[idx] * stepLenSamples;
  if (d > ECHO_LEN - 4) d = ECHO_LEN - 4;
  echoDelayTarget = d;
  if (echoDelayCur < 1.0f) echoDelayCur = d;
}

static inline float echoRead(const float *b, float rp) {
  int i0 = (int)rp;
  float fr = rp - (float)i0;
  float x0 = b[i0 & ECHO_MASK];
  float x1 = b[(i0 + 1) & ECHO_MASK];
  return x0 + (x1 - x0) * fr;
}

static inline void echoProcess(float in, float &outL, float &outR) {
  if (!echoL || !echoR) { outL = outR = in; return; }

  // glide to the new delay time so tempo/time changes sweep instead of clicking
  echoDelayCur += (echoDelayTarget - echoDelayCur) * 0.0002f;
  float rp = (float)echoW - echoDelayCur;
  if (rp < 0) rp += ECHO_LEN;

  float a = echoRead(echoL, rp);
  float b = echoPing ? echoRead(echoR, rp) : a;

  const float lpk = 0.55f;      // darkens each repeat a little
  if (echoPing) {
    echoLpL += lpk * (b * echoFb - echoLpL);   // right feeds left
    echoLpR += lpk * (a * echoFb - echoLpR);   // left feeds right
    echoL[echoW] = in + fastTanh(echoLpL);
    echoR[echoW] = fastTanh(echoLpR);
  } else {
    echoLpL += lpk * (a * echoFb - echoLpL);
    echoL[echoW] = in + fastTanh(echoLpL);
  }
  echoW = (echoW + 1) & ECHO_MASK;

  outL = in * echoDry + a * echoWet;
  outR = in * echoDry + b * echoWet;
}

// ---------------- Audio task ----------------
void audioTask(void *) {
  static int16_t buf[BLOCK * 2];
  for (;;) {
    handleEvents();
    updateCoefs();
    updateEcho();
    float peak = 0;
    for (int i = 0; i < BLOCK; i++) {
#if DEMO_SEQ
      demoTick();
#endif
      float f = renderSample();
      float l, r;
      echoProcess(f, l, r);
      float a = fmaxf(fabsf(l), fabsf(r));
      if (a > peak) peak = a;
      if (l > 1.0f) l = 1.0f; else if (l < -1.0f) l = -1.0f;
      if (r > 1.0f) r = 1.0f; else if (r < -1.0f) r = -1.0f;
      buf[2 * i]     = (int16_t)(l * 32767.0f);
      buf[2 * i + 1] = (int16_t)(r * 32767.0f);
    }
    uiLevel = peak;
    size_t written;
    i2s_write(I2S_NUM_0, buf, sizeof(buf), &written, portMAX_DELAY);   // blocks until DMA has room
  }
}

// ======================= UI: LCD + encoder (runs on core 0) =======================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 _panel;
  lgfx::Bus_SPI      _bus;
#if LCD_BL >= 0
  lgfx::Light_PWM    _light;
#endif
public:
  LGFX() {
    {
      auto cfg = _bus.config();
      cfg.spi_host   = SPI3_HOST;
      cfg.spi_mode   = 0;
      cfg.freq_write = LCD_SPI_MHZ * 1000000;
      cfg.freq_read  = 16000000;
      cfg.spi_3wire  = true;
      cfg.use_lock   = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = LCD_SCK;
      cfg.pin_mosi = LCD_MOSI;
      cfg.pin_miso = -1;
      cfg.pin_dc   = LCD_DC;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs   = LCD_CS;
      cfg.pin_rst  = LCD_RST;
      cfg.pin_busy = -1;
      cfg.panel_width  = 320;
      cfg.panel_height = 480;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable   = false;
      cfg.invert     = LCD_INVERT;
      cfg.rgb_order  = LCD_BGR;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      _panel.config(cfg);
    }
#if LCD_BL >= 0
    {
      auto cfg = _light.config();
      cfg.pin_bl = LCD_BL;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
#endif
    setPanel(&_panel);
  }
};
static LGFX tft;

// ---- Parameters shown / edited on screen ----
enum { P_CUTOFF, P_RESO, P_ENVMOD, P_DECAY, P_ACCENT, P_DRIVE, P_WAVE, P_TEMPO,
       P_ECHOMIX, P_REPEAT, P_ECHOTIME, P_PING, P_COUNT };
static const char *pNames[P_COUNT] = { "CUTOFF", "RESO", "ENV MOD", "DECAY", "ACCENT", "DRIVE", "WAVE", "TEMPO",
                                       "ECHO MIX", "REPEAT", "ECHO TIME", "PING-PONG" };
static int selParam = 0;

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

static float getNorm(int i) {
  switch (i) {
    case P_CUTOFF: return pCutoff;
    case P_RESO:   return pReso;
    case P_ENVMOD: return pEnvMod;
    case P_DECAY:  return pDecay;
    case P_ACCENT: return pAccent;
    case P_DRIVE:  return pDrive;
    case P_WAVE:   return pSquare ? 1.0f : 0.0f;
    case P_TEMPO:  return ((int)(bpm + 0.5f) - 60) / 140.0f;
    case P_ECHOMIX:  return pEchoMix;
    case P_REPEAT:   return pRepeat;
    case P_ECHOTIME: return (int)pEchoTime / 5.0f;
    case P_PING:     return pPing ? 1.0f : 0.0f;
  }
  return 0;
}

static void adjustParam(int i, int dir, int mult) {
  float d = 0.01f * dir * mult;
  switch (i) {
    case P_CUTOFF: pCutoff = clamp01(pCutoff + d); break;
    case P_RESO:   pReso   = clamp01(pReso   + d); break;
    case P_ENVMOD: pEnvMod = clamp01(pEnvMod + d); break;
    case P_DECAY:  pDecay  = clamp01(pDecay  + d); break;
    case P_ACCENT: pAccent = clamp01(pAccent + d); break;
    case P_DRIVE:  pDrive  = clamp01(pDrive  + d); break;
    case P_WAVE:   pSquare = (dir > 0); break;       // clockwise = square, anti-clockwise = saw
    case P_ECHOMIX: pEchoMix = clamp01(pEchoMix + d); break;
    case P_REPEAT:  pRepeat  = clamp01(pRepeat  + d); break;
    case P_ECHOTIME: {
      int t = (int)pEchoTime + dir;                   // one division per detent
      pEchoTime = t < 0 ? 0 : (t > 5 ? 5 : t);
    } break;
    case P_PING:   pPing = (dir > 0); break;
    case P_TEMPO: {
      int b = (int)bpm + dir * mult;
      bpm = b < 60 ? 60 : (b > 200 ? 200 : b);
    } break;
  }
}

static void valueStr(int i, char *buf, size_t n) {
  switch (i) {
    case P_WAVE:  snprintf(buf, n, "%s", pSquare ? "SQR" : "SAW"); break;
    case P_TEMPO:
      if (extSync) snprintf(buf, n, "EXT %d", (int)(bpm + 0.5f));
      else         snprintf(buf, n, "%d BPM", (int)(bpm + 0.5f));
      break;
    case P_ECHOMIX: case P_REPEAT: case P_ECHOTIME: case P_PING:
      if (!echoL) { snprintf(buf, n, "N/A"); break; }      // PSRAM not available
      if (i == P_ECHOTIME)   snprintf(buf, n, "%s", echoNames[(int)pEchoTime]);
      else if (i == P_PING)  snprintf(buf, n, "%s", pPing ? "ON" : "OFF");
      else                   snprintf(buf, n, "%d%%", (int)(getNorm(i) * 100.0f + 0.5f));
      break;
    default:      snprintf(buf, n, "%d%%", (int)(getNorm(i) * 100.0f + 0.5f));
  }
}

static void noteName(int n, char *buf, size_t sz) {
  static const char *nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
  if (n < 0) { snprintf(buf, sz, "--"); return; }
  snprintf(buf, sz, "%s%d", nn[n % 12], n / 12 - 1);
}

// ---- Layout (480x320 landscape) ----
static const int CW = 228, CH = 34, MX = 8, TOPY = 34;
static inline int cellX(int i) { return MX + (i % 2) * (CW + 8); }
static inline int cellY(int i) { return TOPY + (i / 2) * (CH + 4); }
static const int STEP_Y = 274, STEP_H = 20, METER_Y = 302, METER_H = 6, METER_X = 16, METER_W = 448;

static uint16_t cBG, cPanel, cPanel2, cText, cDim, cSel, cBar, cBarBg, cAcc, cSlide, cGate, cTitle, cPlay;

static void initColors() {
  cBG     = tft.color565(8, 8, 12);
  cPanel  = tft.color565(28, 30, 40);
  cPanel2 = tft.color565(48, 52, 68);
  cText   = tft.color565(235, 235, 240);
  cDim    = tft.color565(95, 100, 115);
  cSel    = tft.color565(255, 190, 40);
  cBar    = tft.color565(60, 200, 120);
  cBarBg  = tft.color565(12, 14, 20);
  cAcc    = tft.color565(255, 70, 70);
  cSlide  = tft.color565(70, 150, 255);
  cGate   = tft.color565(80, 255, 120);
  cTitle  = tft.color565(255, 120, 40);
  cPlay   = tft.color565(90, 75, 15);
}

static void drawCell(int i, bool sel) {
  int x = cellX(i), y = cellY(i);
  char val[16];
  valueStr(i, val, sizeof(val));

  tft.fillRoundRect(x, y, CW, CH, 6, cPanel);
  tft.drawRoundRect(x, y, CW, CH, 6, sel ? cSel : cPanel2);
  if (sel) tft.drawRoundRect(x + 1, y + 1, CW - 2, CH - 2, 5, cSel);

  tft.setTextSize(2);
  tft.setTextColor(sel ? cSel : cText, cPanel);
  tft.setTextDatum(lgfx::top_left);
  tft.drawString(pNames[i], x + 10, y + 3);
  tft.setTextDatum(lgfx::top_right);
  tft.drawString(val, x + CW - 10, y + 3);

  if (i != P_WAVE && i != P_PING) {
    int bw = CW - 20;
    tft.fillRect(x + 10, y + 24, bw, 6, cBarBg);
    int fw = (int)(clamp01(getNorm(i)) * bw);
    if (fw > 0) tft.fillRect(x + 10, y + 24, fw, 6, sel ? cSel : cBar);
  }
}

// ======================= Step sequencer: patterns, chain, editing, saving =======================
// (needs DEMO_SEQ 1, which provides the pattern bank, pattern lengths and the chain)
enum { PG_SOUND, PG_SEQ };
enum { SF_NOTE, SF_ACC, SF_SLD, SF_TIE, SF_PAT, SF_LEN, SF_MODE, SF_TRANS, SF_CHAIN, SF_REPS, SF_CLOCK, SF_COUNT };
static int page = PG_SOUND;
static int seqCursor = 0, seqField = SF_NOTE, seqLastNote = 45;
static int edPat = 0;               // pattern shown and edited on the sequencer page
static int chainCursor = 0;         // chain slot being edited
static int8_t trnBase[16];          // the pattern's notes when the TRN field was entered (so 0 can restore them)
static bool trnBaseValid = false;
static int trnBasePat = -1;
static bool seqOpened = false;       // the sequencer page has been opened since power-up
static int trnNet = 0;             // semitones transposed so far in this visit to the TRN field (display only)
static volatile uint32_t patVersion = 1;     // bumps on every edit so the screen knows to redraw
static bool patDirty = false;
static uint32_t patEditMs = 0;
static bool btnDown = false, btnTurned = false;
static Preferences prefs;

static inline uint32_t hmix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

// Pattern names: bank letter + number, A01 .. D16
static void patLabel(int p, char *buf, size_t n) { snprintf(buf, n, "%c%02d", 'A' + (p >> 4), (p & 15) + 1); }

static void patTouch() { patVersion = patVersion + 1; patDirty = true; patEditMs = millis(); }

static void patSanitize(Step *s, int count) {      // sanity-check data that came out of flash
  for (int i = 0; i < count; i++) {
    if (s[i].note != -1 && (s[i].note < 24 || s[i].note > 96)) s[i].note = -1;
    s[i].flags &= (F_ACC | F_SLIDE | F_TIE);
  }
}

static void patSave() {
  if (prefs.begin("tb303", false)) {
    prefs.putBytes("bank2", bank, sizeof(bank));
    prefs.putBytes("plen", patLen, sizeof(patLen));
    prefs.putBytes("chain2", chain, sizeof(chain));
    prefs.putBytes("crep", chainRep, sizeof(chainRep));
    prefs.putUChar("chmode", chainMode ? 1 : 0);
    prefs.putUChar("clkmode", clockMode);
    prefs.end();
  }
}

// Runs once in setup(), before the audio task starts, so it can read straight into the live arrays.
// Older saves (16 patterns, or a single pattern) are still understood.
static void patLoad() {
  if (!prefs.begin("tb303", true)) return;   // nothing saved yet
  if (prefs.getBytesLength("bank2") == sizeof(bank)) {
    prefs.getBytes("bank2", bank, sizeof(bank));
    patSanitize(&bank[0][0], NPAT * 16);
  } else if (prefs.getBytesLength("bank") == 16 * 16 * sizeof(Step)) {   // earlier 16-pattern save
    prefs.getBytes("bank", bank, 16 * 16 * sizeof(Step));
    patSanitize(&bank[0][0], 16 * 16);
  } else if (prefs.getBytesLength("pat") == 16 * sizeof(Step)) {         // earliest single-pattern save
    prefs.getBytes("pat", bank[0], 16 * sizeof(Step));
    patSanitize(bank[0], 16);
  }
  if (prefs.getBytesLength("plen") == sizeof(patLen)) {
    prefs.getBytes("plen", patLen, sizeof(patLen));
    for (int q = 0; q < NPAT; q++) if (patLen[q] < 1 || patLen[q] > 16) patLen[q] = 16;
  }
  if (prefs.getBytesLength("chain2") == CHAIN_LEN) {
    prefs.getBytes("chain2", chain, sizeof(chain));
  } else if (prefs.getBytesLength("chain") == 16) {                       // earlier 16-slot chain
    prefs.getBytes("chain", chain, 16);
  }
  for (int k = 0; k < CHAIN_LEN; k++) if (chain[k] >= NPAT) chain[k] = CH_EMPTY;
  if (prefs.getBytesLength("crep") == CHAIN_LEN) {
    prefs.getBytes("crep", chainRep, sizeof(chainRep));
    for (int k = 0; k < CHAIN_LEN; k++) if (chainRep[k] < 1 || chainRep[k] > MAX_REPEAT) chainRep[k] = 1;
  }
  chainMode = prefs.getUChar("chmode", 0) != 0;
  {
    uint8_t cm = prefs.getUChar("clkmode", CLK_AUTO);
    clockMode = (cm <= CLK_AUTO) ? cm : CLK_AUTO;
  }
  prefs.end();
}

// Save a couple of seconds after the last edit, but only while nothing is sounding:
// a flash write briefly stalls the cache, which could glitch audio that is playing.
static void patMaintain() {
  if (patDirty && !demoRun && !gate && millis() - patEditMs > 2000) {
    patDirty = false;
    patSave();
  }
}

static bool patIsEmpty(int q) {
  for (int s = 0; s < 16; s++) if (bank[q][s].note >= 0 || (bank[q][s].flags & F_TIE)) return false;
  return true;
}

// Set the edited pattern's transposition to `net` semitones relative to the key it had when you entered
// the TRN field (net = 0 puts it back exactly as it was). Refuses if any note would leave C1..C7.
static bool patSetTranspose(int net) {
  if (!trnBaseValid || trnBasePat != edPat) {          // remember the starting key
    for (int s = 0; s < 16; s++) trnBase[s] = bank[edPat][s].note;
    trnBaseValid = true;
    trnBasePat = edPat;
    trnNet = 0;
  }
  for (int s = 0; s < 16; s++) {
    int n = trnBase[s];
    if (n >= 0 && (n + net < 24 || n + net > 96)) return false;
  }
  for (int s = 0; s < 16; s++)
    if (trnBase[s] >= 0) bank[edPat][s].note = (int8_t)(trnBase[s] + net);
  trnNet = net;
  patTouch();
  return true;
}

static void seqPreview(const Step &s) {
  if (s.note < 0 || demoRun) return;
  Ev e = { EV_PREVIEW, (uint8_t)s.note, (uint8_t)((s.flags & F_ACC) ? 1 : 0) };
  xQueueSend(evq, &e, 0);
}

// ACC / SLD / TIE are skipped when cycling fields if they have their own button
static bool fieldHasButton(int f) {
  if (!CYCLE_SKIP_BUTTON_FIELDS) return false;
  return (f == SF_ACC && BTN_ACC >= 0) || (f == SF_SLD && BTN_SLIDE >= 0) || (f == SF_TIE && BTN_TIE >= 0);
}

static void seqPress() {
  trnNet = 0; trnBaseValid = false;                                   // the TRN readout restarts each time you change field
  for (int i = 0; i < SF_COUNT; i++) {
    seqField = (seqField + 1) % SF_COUNT;
    if (!fieldHasButton(seqField)) break;
  }
}

// Hold the button and turn. Depends on the field:
//   PAT          : duplicate this pattern into the next/previous pattern, but only if that one is empty
//                  (otherwise it just selects it, so nothing is ever overwritten)
//   CHAIN / REPS : move along the chain slots
//   other        : move along the 16 steps
static void seqHoldTurn(int dir) {
  if (seqField == SF_PAT) {
    int dst = (edPat + dir + NPAT) % NPAT;
    if (patIsEmpty(dst)) {
      memcpy(bank[dst], bank[edPat], sizeof(bank[dst]));
      patLen[dst] = patLen[edPat];
      patTouch();
    }
    edPat = dst;
    trnNet = 0; trnBaseValid = false;
    queuedPat = (uint8_t)dst;
    patVersion = patVersion + 1;
  } else if (seqField == SF_CHAIN || seqField == SF_REPS) {
    chainCursor = (chainCursor + dir + CHAIN_LEN) % CHAIN_LEN;
  } else {
    seqCursor = (seqCursor + dir + 16) & 15;
  }
}

// Encoder turn on the sequencer page: edit the selected field
static void seqTurn(int dir, int mult) {
  Step &s = bank[edPat][seqCursor];
  switch (seqField) {
    case SF_NOTE: {
      int n = s.note;
      if (n < 0) {
        if (dir < 0) return;                  // already a rest
        n = seqLastNote;                      // leave the rest at the last note used
      } else {
        n += (mult >= 5) ? 12 * dir : dir;    // turn fast = octave jumps
        if (n < 24) n = -1;                   // below the range = rest
        if (n > 96) n = 96;
      }
      s.note = (int8_t)n;
      s.flags &= (uint8_t)~F_TIE;             // entering a note makes this a normal step again
      if (n >= 0) seqLastNote = n;
      patTouch();
      seqPreview(s);
    } break;
    case SF_ACC:
      if (dir > 0) s.flags |= F_ACC; else s.flags &= (uint8_t)~F_ACC;
      patTouch();
      seqPreview(s);
      break;
    case SF_SLD:
      if (dir > 0) s.flags |= F_SLIDE; else s.flags &= (uint8_t)~F_SLIDE;
      patTouch();
      break;
    case SF_TIE:                              // clockwise = tie to the previous note, anticlockwise = normal step
      if (dir > 0) s.flags |= F_TIE; else s.flags &= (uint8_t)~F_TIE;
      patTouch();
      break;
    case SF_PAT:                              // choose which pattern to edit (and to play next); fast turn = a whole bank
      edPat = (edPat + dir * ((mult >= 5) ? 16 : 1) + NPAT) % NPAT;
      trnNet = 0; trnBaseValid = false;
      queuedPat = (uint8_t)edPat;
      patVersion = patVersion + 1;
      break;
    case SF_LEN: {                            // how many steps this pattern plays (1..16)
      int l = patLen[edPat] + dir;
      if (l < 1) l = 1;
      if (l > 16) l = 16;
      patLen[edPat] = (uint8_t)l;
      patTouch();
    } break;
    case SF_MODE:                             // clockwise = follow the chain, anticlockwise = loop one pattern
      chainMode = (dir > 0);
      patTouch();
      break;
    case SF_TRANS: {                          // transpose the whole pattern: 1 semitone per click, fast = an octave
      int d = dir * ((mult >= 5) ? 12 : 1);
      bool ok = patSetTranspose(trnNet + d);
      if (!ok && mult >= 5) ok = patSetTranspose(trnNet + dir);   // an octave won't fit: try one semitone
      if (ok) seqPreview(s);                  // hear the step under the cursor in the new key (if stopped)
    } break;
    case SF_CHAIN: {                          // set the pattern number in the chain slot
      int v = chain[chainCursor];
      if (v == CH_EMPTY) {
        if (dir < 0) return;
        v = edPat;                            // a new slot starts as the pattern you're editing, played once
        chainRep[chainCursor] = 1;
      } else {
        v += dir * ((mult >= 5) ? 16 : 1);    // fast turn = a whole bank
        if (v < 0) v = CH_EMPTY;              // below A01 = empty slot (ends the chain)
        else if (v >= NPAT) v = NPAT - 1;
      }
      chain[chainCursor] = (uint8_t)v;
      patTouch();
    } break;
    case SF_CLOCK: {                          // INT / EXT / AUTO
      int m = (int)clockMode + dir;
      if (m < CLK_INT) m = CLK_INT;
      if (m > CLK_AUTO) m = CLK_AUTO;
      clockMode = (uint8_t)m;
      patTouch();
    } break;
    case SF_REPS: {                           // how many passes this chain slot plays (1..MAX_REPEAT)
      if (chain[chainCursor] == CH_EMPTY) return;
      int r = chainRep[chainCursor] + dir;
      if (r < 1) r = 1;
      if (r > MAX_REPEAT) r = MAX_REPEAT;
      chainRep[chainCursor] = (uint8_t)r;
      patTouch();
    } break;
  }
}

// ---- Sequencer page drawing: 2 rows x 8 steps, three info rows, chain strip ----
static const int SQ_X0 = 2, SQ_W = 56, SQ_GAP = 4, SQ_Y0 = 34, SQ_H = 56, SQ_ROWGAP = 6;
static const int INFO1_Y = 158, INFO2_Y = 186, INFO3_Y = 214, CHAIN_Y = 244;

static void drawSeqCell(int s, bool playing, bool cursor) {
  int x = SQ_X0 + (s & 7) * (SQ_W + SQ_GAP);
  int y = SQ_Y0 + (s >> 3) * (SQ_H + SQ_ROWGAP);
  const Step &st = bank[edPat][s];
  bool off = s >= patLen[edPat];                // beyond this pattern's length: drawn dimmed
  bool rest = st.note < 0;
  bool tie = (st.flags & F_TIE) != 0;
  uint16_t bg = off ? cBG : (playing ? cPlay : cPanel);

  tft.fillRoundRect(x, y, SQ_W, SQ_H, 6, bg);
  tft.drawRoundRect(x, y, SQ_W, SQ_H, 6, cursor ? cSel : (off ? cBarBg : cPanel2));
  if (cursor) tft.drawRoundRect(x + 1, y + 1, SQ_W - 2, SQ_H - 2, 5, cSel);

  char nb[8];
  snprintf(nb, sizeof(nb), "%d", s + 1);
  tft.setTextSize(1);
  tft.setTextColor(off ? cPanel2 : cDim, bg);
  tft.setTextDatum(lgfx::top_left);
  tft.drawString(nb, x + 5, y + 4);

  char nt[8];
  if (tie) snprintf(nt, sizeof(nt), "TIE");
  else if (rest) snprintf(nt, sizeof(nt), "---");
  else noteName(st.note, nt, sizeof(nt));
  tft.setTextSize(2);
  tft.setTextColor(off ? cPanel2 : (tie ? cBar : (rest ? cDim : cText)), bg);
  tft.setTextDatum(lgfx::middle_center);
  tft.drawString(nt, x + SQ_W / 2, y + 24);

  int cy = y + SQ_H - 16;                       // accent, slide and tie chips
  bool a = !off && (st.flags & F_ACC), sl = !off && (st.flags & F_SLIDE), tl = !off && tie;
  tft.setTextSize(1);
  tft.fillRoundRect(x + 3, cy, 15, 12, 3, a ? cAcc : cBarBg);
  tft.setTextColor(a ? cText : cPanel2, a ? cAcc : cBarBg);
  tft.drawString("A", x + 10, cy + 6);
  tft.fillRoundRect(x + 20, cy, 15, 12, 3, sl ? cSlide : cBarBg);
  tft.setTextColor(sl ? cText : cPanel2, sl ? cSlide : cBarBg);
  tft.drawString("S", x + 27, cy + 6);
  tft.fillRoundRect(x + 37, cy, 15, 12, 3, tl ? cBar : cBarBg);
  tft.setTextColor(tl ? cBG : cPanel2, tl ? cBar : cBarBg);
  tft.drawString("T", x + 44, cy + 6);
}

static void drawSeqInfo() {
  const Step &st = bank[edPat][seqCursor];
  char r1[5][20], r2[4][20], r3[3][24], nn[8], pl[8], sl[8], cl[16];
  if (st.flags & F_TIE) snprintf(nn, sizeof(nn), "TIE");
  else if (st.note < 0) snprintf(nn, sizeof(nn), "REST");
  else noteName(st.note, nn, sizeof(nn));
  snprintf(r1[0], 20, "ST %02d", seqCursor + 1);
  snprintf(r1[1], 20, "NOTE %s", nn);
  snprintf(r1[2], 20, "ACC %s", (st.flags & F_ACC) ? "ON" : "OFF");
  snprintf(r1[3], 20, "SLD %s", (st.flags & F_SLIDE) ? "ON" : "OFF");
  snprintf(r1[4], 20, "TIE %s", (st.flags & F_TIE) ? "ON" : "OFF");

  patLabel(edPat, pl, sizeof(pl));
  snprintf(r2[0], 20, "PAT %s", pl);
  snprintf(r2[1], 20, "LEN %02d", patLen[edPat]);
  snprintf(r2[2], 20, "MODE %s", chainMode ? "CHAIN" : "PATT");
  snprintf(r2[3], 20, "TRN %+d", trnNet);

  int cv = chain[chainCursor];
  if (cv == CH_EMPTY) {
    snprintf(r3[0], 24, "SLOT %02d --", chainCursor + 1);
    snprintf(r3[1], 24, "REPS --");
  } else {
    patLabel(cv, sl, sizeof(sl));
    snprintf(r3[0], 24, "SLOT %02d %s", chainCursor + 1, sl);
    snprintf(r3[1], 24, "REPS %d", chainRep[chainCursor]);
  }
  int chainLen = 0;
  while (chainLen < CHAIN_LEN && chain[chainLen] != CH_EMPTY) chainLen++;
  snprintf(cl, sizeof(cl), "%d SLOTS", chainLen);
  snprintf(r3[2], 24, "CLOCK %s", clockMode == CLK_INT ? "INT" : (clockMode == CLK_EXT ? "EXT" : "AUTO"));

  tft.fillRect(0, INFO1_Y - 2, 480, 84, cBG);
  tft.setTextSize(2);
  tft.setTextDatum(lgfx::top_left);

  // row 1: step fields (ST itself is just a label)
  const int x1[5]  = { 6, 76, 196, 292, 388 };
  const int bx1[5] = { 0, 72, 192, 288, 384 };
  const int bw1[5] = { 0, 116, 92, 92, 92 };
  for (int i = 0; i < 5; i++) {
    bool active = (i >= 1 && seqField == SF_NOTE + (i - 1));
    if (active) tft.drawRoundRect(bx1[i], INFO1_Y, bw1[i], 24, 5, cSel);
    tft.setTextColor(active ? cSel : cText, cBG);
    tft.drawString(r1[i], x1[i], INFO1_Y + 4);
  }
  // row 2: pattern fields
  const int x2[4]  = { 6, 130, 240, 386 };
  const int bx2[4] = { 2, 126, 236, 382 };
  const int bw2[4] = { 100, 88, 136, 94 };
  const int f2[4]  = { SF_PAT, SF_LEN, SF_MODE, SF_TRANS };
  for (int i = 0; i < 4; i++) {
    bool active = (seqField == f2[i]);
    if (active) tft.drawRoundRect(bx2[i], INFO2_Y, bw2[i], 24, 5, cSel);
    tft.setTextColor(active ? cSel : cText, cBG);
    tft.drawString(r2[i], x2[i], INFO2_Y + 4);
  }
  // row 3: chain slot fields, then how many slots the chain has
  const int x3[3]  = { 6, 170, 290 };
  const int bx3[3] = { 2, 166, 286 };
  const int bw3[3] = { 148, 100, 132 };
  const int f3[3]  = { SF_CHAIN, SF_REPS, SF_CLOCK };
  for (int i = 0; i < 3; i++) {
    bool active = (seqField == f3[i]);
    if (active) tft.drawRoundRect(bx3[i], INFO3_Y, bw3[i], 24, 5, cSel);
    tft.setTextColor(active ? cSel : cText, cBG);
    tft.drawString(r3[i], x3[i], INFO3_Y + 4);
  }
  // green = the MIDI keyboard is editing right now (step entry, or transpose)
  if (midiEditMode == 1) { tft.setTextColor(cBar, cBG); tft.drawString(r1[0], x1[0], INFO1_Y + 4); }
  if (midiEditMode == 2) { tft.setTextColor(cBar, cBG); tft.drawString(r2[3], x2[3], INFO2_Y + 4); }
}

// The chain strip shows 16 of the 64 slots at a time. It follows the slot you are editing,
// or the slot that is playing when you are not editing the chain.
static int chainViewStart() {
  int ref = chainCursor;
  if (seqField != SF_CHAIN && seqField != SF_REPS && chainMode && demoRun && (int)uiChainPos >= 0) ref = uiChainPos;
  return (ref / 16) * 16;
}

static void drawChainStrip() {
  int vs = chainViewStart();
  int chainLen = 0;
  while (chainLen < CHAIN_LEN && chain[chainLen] != CH_EMPTY) chainLen++;
  tft.fillRect(0, CHAIN_Y - 2, 480, 26, cBG);
  tft.setTextSize(1);
  tft.setTextDatum(lgfx::middle_center);
  char pg[6];
  snprintf(pg, sizeof(pg), "%d", vs / 16 + 1);           // which group of 16 slots is showing
  tft.setTextColor(cDim, cBG);
  tft.drawString(pg, 8, CHAIN_Y + 11);
  for (int k = 0; k < 16; k++) {
    int slot = vs + k;
    int x = 16 + k * 28;
    bool inChain = slot < chainLen;
    bool nowPlaying = chainMode && demoRun && slot == (int)uiChainPos;
    uint16_t bg = nowPlaying ? cPlay : (inChain ? cPanel2 : cBarBg);
    tft.fillRect(x, CHAIN_Y, 26, 22, bg);
    if ((seqField == SF_CHAIN || seqField == SF_REPS) && slot == chainCursor)
      tft.drawRect(x - 1, CHAIN_Y - 1, 28, 24, cSel);
    if (chain[slot] != CH_EMPTY) {
      char b[8];
      patLabel(chain[slot], b, sizeof(b));
      bool rep = chainRep[slot] > 1;
      tft.setTextColor(inChain ? cText : cDim, bg);
      tft.drawString(b, x + 13, CHAIN_Y + (rep ? 7 : 11));
      if (rep) {
        char r[8];
        snprintf(r, sizeof(r), "x%d", chainRep[slot]);
        tft.setTextColor(cSel, bg);
        tft.drawString(r, x + 13, CHAIN_Y + 16);
      }
    } else {
      tft.setTextColor(cDim, bg);
      tft.drawString("-", x + 13, CHAIN_Y + 11);
    }
  }
}

static void drawSteps(int cur) {
#if DEMO_SEQ
  int mp = (uiStep >= 0) ? (int)uiPlayPat : edPat;   // playing pattern, or the edited one when stopped
  int len = patLen[mp];
  for (int s = 0; s < 16; s++) {
    int x = 16 + s * 28;
    if (s >= len) {                                  // beyond this pattern's length
      tft.fillRect(x, STEP_Y, 26, STEP_H, cBG);
      tft.drawRect(x, STEP_Y, 26, STEP_H, cBarBg);
      continue;
    }
    bool tie = (bank[mp][s].flags & F_TIE) != 0;
    bool rest = bank[mp][s].note < 0 && !tie;
    uint16_t col = (s == cur) ? cSel : (rest ? cBarBg : cPanel2);
    tft.fillRect(x, STEP_Y, 26, STEP_H, col);
    if (!rest && (bank[mp][s].flags & F_ACC))   tft.fillRect(x, STEP_Y, 26, 4, cAcc);
    if (!rest && (bank[mp][s].flags & F_SLIDE)) tft.fillRect(x, STEP_Y + STEP_H - 4, 26, 4, cSlide);
    if (tie) tft.fillRect(x, STEP_Y + 8, 26, 4, cBar);
  }
#endif
}

static void drawStatus(bool g, int note, bool acc, bool sld, int modeIdx, int patNo) {
  tft.fillRect(140, 4, 336, 26, cBG);
  tft.fillCircle(152, 17, 7, g ? cGate : cPanel2);

  char nb[8];
  noteName(note, nb, sizeof(nb));
  tft.setTextSize(2);
  tft.setTextDatum(lgfx::top_left);
  tft.setTextColor(g ? cText : cDim, cBG);
  tft.drawString(nb, 172, 8);
  tft.setTextColor((acc && g) ? cAcc : cPanel2, cBG);
  tft.drawString("ACC", 250, 8);
  tft.setTextColor((sld && g) ? cSlide : cPanel2, cBG);
  tft.drawString("SLD", 306, 8);
  char pb[8];
  patLabel(patNo, pb, sizeof(pb));                  // e.g. A01
  tft.setTextColor(cTitle, cBG);
  tft.drawString(pb, 350, 8);

  static const char *modes[3] = { "PLAYING", "MIDI", "STOPPED" };
  tft.setTextColor(cSel, cBG);
  tft.setTextDatum(lgfx::top_right);
  tft.drawString(modes[modeIdx], 472, 8);
}

// Tags beside the title, visible on both pages:
//   EXT        = following MIDI clock
//   KB STEP    = the MIDI keyboard is entering steps
//   TRN +n     = the MIDI keyboard is transposing the pattern (n semitones so far)
static void drawTags(int ext, int kb, int trn) {
  tft.fillRect(88, 4, 50, 26, cBG);
  tft.setTextDatum(lgfx::top_left);
  if (ext && !kb) {                                   // just EXT: the larger style
    tft.setTextSize(2);
    tft.setTextColor(cSel, cBG);
    tft.drawString("EXT", 96, 8);
    return;
  }
  tft.setTextSize(1);
  if (ext) {
    tft.setTextColor(cSel, cBG);
    tft.drawString("EXT", 92, 7);
  }
  if (kb) {
    char b[12];
    if (kb == 2) snprintf(b, sizeof(b), "TRN %+d", trn);
    else         snprintf(b, sizeof(b), "KB STEP");
    tft.setTextColor(cBar, cBG);
    tft.drawString(b, 92, ext ? 19 : 12);
  }
}

static int lastKey[P_COUNT], lastSelFlag[P_COUNT];
static int lastStatusKey = -1, lastStep = -2, lastMeterW = 0;
static int lastPage = -1;
static int lastExtShown = -1;
static uint32_t lastPatVersion = 0, lastInfoKey = 0xFFFFFFFF, lastChainKey = 0xFFFFFFFF;
static uint32_t seqCellKey[16];

static void uiDrawAll() {
  tft.fillScreen(cBG);
  tft.setTextSize(2);
  tft.setTextColor(cTitle, cBG);
  tft.setTextDatum(lgfx::top_left);
  tft.drawString("TB-303", 8, 8);
  tft.fillRect(METER_X, METER_Y, METER_W, METER_H, cBarBg);
  for (int i = 0; i < P_COUNT; i++) { lastKey[i] = -9999; lastSelFlag[i] = -1; }
  lastStatusKey = -1; lastStep = -2; lastMeterW = 0;
  lastPage = -1;                          // forces the page content to redraw
  lastExtShown = -1;
}

static void uiRedraw() {
  // page change: clear the content area and force everything on it to redraw
  int pg = page;
  if (pg != lastPage) {
    tft.fillRect(0, 32, 480, 240, cBG);
    for (int i = 0; i < P_COUNT; i++) { lastKey[i] = -9999; lastSelFlag[i] = -1; }
    for (int i = 0; i < 16; i++) seqCellKey[i] = 0xFFFFFFFF;
    lastInfoKey = 0xFFFFFFFF;
    lastChainKey = 0xFFFFFFFF;
    lastPage = pg;
  }

  if (pg == PG_SOUND) {
    // parameter cells (only those that changed)
    for (int i = 0; i < P_COUNT; i++) {
      int key = (int)(getNorm(i) * 1000.0f);
      if (i == P_TEMPO && extSync) key += 100000;   // redraw when the clock source changes
      int sel = (i == selParam) ? 1 : 0;
      if (key != lastKey[i] || sel != lastSelFlag[i]) {
        drawCell(i, sel);
        lastKey[i] = key;
        lastSelFlag[i] = sel;
      }
    }
  } else {
    // sequencer page: redraw only what changed
    int playing = (edPat == (int)uiPlayPat) ? (int)uiStep : -1;
    int cur = seqCursor;
    int elen = patLen[edPat];
    for (int s = 0; s < 16; s++) {
      const Step &q = bank[edPat][s];
      uint32_t k = (uint32_t)(q.note + 1) | ((uint32_t)q.flags << 8) |
                   ((s == cur) ? 0x1000u : 0u) | ((s == playing) ? 0x2000u : 0u) | ((s >= elen) ? 0x4000u : 0u);
      if (k != seqCellKey[s]) {
        drawSeqCell(s, s == playing, s == cur);
        seqCellKey[s] = k;
      }
    }
    int chainLen = 0;
    while (chainLen < CHAIN_LEN && chain[chainLen] != CH_EMPTY) chainLen++;
    const Step &cs = bank[edPat][cur];
    uint32_t ik = 2166136261u;
    ik = hmix(ik, cur);               ik = hmix(ik, seqField);
    ik = hmix(ik, cs.note + 1);       ik = hmix(ik, cs.flags);
    ik = hmix(ik, edPat);             ik = hmix(ik, elen);
    ik = hmix(ik, chainMode ? 1 : 0); ik = hmix(ik, chainCursor);
    ik = hmix(ik, chain[chainCursor]); ik = hmix(ik, chainRep[chainCursor]);
    ik = hmix(ik, chainLen);          ik = hmix(ik, trnNet);  ik = hmix(ik, clockMode);  ik = hmix(ik, midiEditMode);
    if (ik != lastInfoKey) {
      drawSeqInfo();
      lastInfoKey = ik;
    }
    uint32_t ck = 2166136261u;
    for (int k = 0; k < CHAIN_LEN; k++) { ck = hmix(ck, chain[k]); ck = hmix(ck, chainRep[k]); }
    ck = hmix(ck, chainCursor);
    ck = hmix(ck, (seqField == SF_CHAIN || seqField == SF_REPS) ? 1 : 0);
    ck = hmix(ck, (uint32_t)(uiChainPos + 1));
    ck = hmix(ck, chainMode ? 1 : 0); ck = hmix(ck, demoRun ? 1 : 0);
    ck = hmix(ck, chainViewStart());
    if (ck != lastChainKey) {
      drawChainStrip();
      lastChainKey = ck;
    }
  }

  // status bar
  bool g = gate, acc = accentOn, sld = slideOn;
  int note = uiNote;
  int modeIdx = 2;
#if DEMO_SEQ
  if (demoRun) modeIdx = 0; else
#endif
  if (midiMode) modeIdx = 1;
  int patNo = (uiStep >= 0) ? (int)uiPlayPat : edPat;     // 0-based pattern index
  int statusKey = (g ? 1 : 0) | (acc ? 2 : 0) | (sld ? 4 : 0) | (modeIdx << 3) | ((note + 1) << 6) | (patNo << 16);
  if (statusKey != lastStatusKey) {
    drawStatus(g, note, acc, sld, modeIdx, patNo);
    lastStatusKey = statusKey;
  }

  // title tags: EXT and the keyboard's job
  int kbNow = midiEditMode;
  int tagKey = (extSync ? 1 : 0) | (kbNow << 1) | ((kbNow == 2 ? (trnNet + 200) : 0) << 4);
  if (tagKey != lastExtShown) {
    drawTags(extSync ? 1 : 0, kbNow, trnNet);
    lastExtShown = tagKey;
  }

  // step playhead
  int st = uiStep;
  if (st != lastStep || patVersion != lastPatVersion) {
    drawSteps(st);
    lastStep = st;
    lastPatVersion = patVersion;
  }

  // level meter with smooth fall-off
  static float lvl = 0;
  float l = uiLevel;
  lvl = (l > lvl) ? l : lvl * 0.9f;
  int w = (int)(clamp01(lvl) * METER_W);
  if (w > lastMeterW) tft.fillRect(METER_X + lastMeterW, METER_Y, w - lastMeterW, METER_H, cBar);
  else if (w < lastMeterW) tft.fillRect(METER_X + w, METER_Y, lastMeterW - w, METER_H, cBarBg);
  lastMeterW = w;
}

// ---- Encoder + button ----
static void encPoll() {
  static const int8_t table[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };
  static uint8_t prev = 0;
  static int acc = 0;
  static uint32_t lastMove = 0;

  uint8_t cur = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  prev = ((prev << 2) | cur) & 0x0F;
  acc += table[prev];

  int dir = 0;
  if (acc >= ENC_STEPS) { acc = 0; dir = 1; }
  else if (acc <= -ENC_STEPS) { acc = 0; dir = -1; }
  if (dir) {
#if ENC_REVERSE
    dir = -dir;
#endif
    uint32_t now = millis();
    uint32_t dt = now - lastMove;
    lastMove = now;
    int mult = dt < 25 ? 5 : (dt < 60 ? 2 : 1);   // turn faster = bigger steps
    if (btnDown) {                               // hold + turn = move between steps
      btnTurned = true;
      if (page == PG_SEQ) seqHoldTurn(dir);
      else page = PG_SEQ;
    } else if (page != PG_SEQ) {
      page = PG_SEQ;                             // first touch only opens the sequencer page
    } else {
      seqTurn(dir, mult);                        // turn = edit the selected field
    }
  }
}

static void buttonPoll() {
  static uint32_t lastEdge = 0;
  uint32_t now = millis();
  bool b = (digitalRead(ENC_BTN) == LOW);

  if (b && !btnDown && now - lastEdge > 15) {
    btnDown = true; btnTurned = false; lastEdge = now;
  } else if (!b && btnDown && now - lastEdge > 15) {
    btnDown = false; lastEdge = now;
    if (!btnTurned) {
      if (page != PG_SEQ) page = PG_SEQ;   // first touch just opens the sequencer page
      else seqPress();                     // short press: next field (NOTE -> ACC -> SLD)
    }
  }
}

// ---- Dedicated RUN button and beat LED ----
static void transportPoll() {
  static bool pressed = false;
  static uint32_t lastEdge = 0;
  uint32_t now = millis();
  bool b = (digitalRead(BTN_RUN) == LOW);
  if (b != pressed && now - lastEdge > 25) {          // 25 ms debounce
    lastEdge = now;
    pressed = b;
    if (b) {                                          // act on the press
      demoRun = !demoRun;                             // start / stop the sequencer
      if (demoRun) midiMode = false;
    }
  }
}

static void ledUpdate() {
  static uint32_t lastBeat = 0, offAt = 0;
  static bool lit = false;
  uint32_t now = millis();
  uint32_t bc = uiBeat;
  if (bc != lastBeat) {                               // a new beat has started
    lastBeat = bc;
    offAt = now + (uiBeatBar ? LED_BAR_MS : LED_BEAT_MS);
    lit = true;
  }
  if (lit && (int32_t)(now - offAt) >= 0) lit = false;
  bool on;
  if (demoRun) {
    on = lit;                                         // playing: pulse on the beat
  } else {
    lit = false;
    on = (LED_IDLE_ON != 0);                          // stopped
  }
  digitalWrite(LED_RUN, on ? HIGH : LOW);
}

// ---- MIDI keyboard as an editor ----
// Step entry (a step field is selected on the sequencer page): the note is written to the selected step.
static void midiStepEntry(uint8_t note, uint8_t vel) {
  int n = note;
  while (n < 24) n += 12;                       // fold notes outside C1..C7 into range
  while (n > 96) n -= 12;
  Step &s = bank[edPat][seqCursor];
  s.note = (int8_t)n;
  s.flags &= (uint8_t)~F_TIE;                   // a played note makes this a normal step again
  if (vel >= 100) s.flags |= F_ACC;             // a hard key press also sets ACCENT (soft ones never clear it)
  seqLastNote = n;
  patTouch();
  seqPreview(s);                                // hear it, if the sequencer is stopped
#if MIDI_STEP_ADVANCE
  int len = patLen[edPat];
  int nxt = seqCursor + 1;
  if (seqCursor < len && nxt >= len) nxt = 0;   // wrap at the pattern length
  else if (nxt > 15) nxt = 0;
  seqCursor = nxt;
#endif
}

// Transpose (the TRN field is selected): the key played sets the transposition, MIDI_TRANSPOSE_ZERO = none.
static void midiTranspose(uint8_t note) {
  if (patSetTranspose((int)note - MIDI_TRANSPOSE_ZERO)) seqPreview(bank[edPat][seqCursor]);
}

// Runs in the UI task. Tells the MIDI thread where keyboard notes should go, and applies queued ones.
static void midiEditPoll() {
  if (page == PG_SEQ) seqOpened = true;
  // The keyboard's role follows the SELECTED FIELD, not the page on screen: turning a pot flips the display to
  // the sound page, but the keyboard keeps doing what it was doing (step entry / transpose).
  uint8_t mode = 0;
#if MIDI_KEYBOARD_EDIT
  if (seqOpened) mode = (seqField == SF_TRANS) ? 2 : ((seqField <= SF_TIE) ? 1 : 0);
#endif
  midiEditMode = mode;
  MidiEdit me;
  while (editQ && xQueueReceive(editQ, &me, 0) == pdTRUE) {
    if (mode == 1) midiStepEntry(me.note, me.vel);
    else if (mode == 2) midiTranspose(me.note);
  }
}

// ---- Step-edit buttons: accent / slide / tie (and optional step left / right) ----
static void editButtonPressed(int i) {
  if (page != PG_SEQ) { page = PG_SEQ; return; }   // first press only opens the sequencer page
  Step &s = bank[edPat][seqCursor];
  switch (i) {
    case 0: s.flags ^= F_ACC;   patTouch(); seqPreview(s); break;   // accent (audition if stopped)
    case 1: s.flags ^= F_SLIDE; patTouch(); break;                  // slide
    case 2: s.flags ^= F_TIE;   patTouch(); break;                  // tie
    case 3:                                                         // previous step / previous chain slot
      if (seqField == SF_CHAIN || seqField == SF_REPS) chainCursor = (chainCursor + CHAIN_LEN - 1) % CHAIN_LEN;
      else seqCursor = (seqCursor + 15) & 15;
      break;
    case 4:                                                         // next step / next chain slot
      if (seqField == SF_CHAIN || seqField == SF_REPS) chainCursor = (chainCursor + 1) % CHAIN_LEN;
      else seqCursor = (seqCursor + 1) & 15;
      break;
  }
}

static void editButtonsPoll() {
  static const int8_t pins[5] = { BTN_ACC, BTN_SLIDE, BTN_TIE, BTN_STEP_PREV, BTN_STEP_NEXT };
  static bool state[5];
  static uint32_t lastEdge[5], lastRepeat[5];
  uint32_t now = millis();
  for (int i = 0; i < 5; i++) {
    if (pins[i] < 0) continue;                       // button not fitted
    bool b = (digitalRead(pins[i]) == LOW);
    if (b != state[i] && now - lastEdge[i] > 25) {   // 25 ms debounce
      lastEdge[i] = now;
      lastRepeat[i] = now;
      state[i] = b;
      if (b) editButtonPressed(i);                   // act on the press
    } else if (b && state[i] && i >= 3 &&
               now - lastEdge[i] > 450 && now - lastRepeat[i] > 110) {
      lastRepeat[i] = now;                           // step buttons auto-repeat while held
      editButtonPressed(i);
    }
  }
}

// ---- Pots through the 4067 mux (one channel scanned per UI loop pass) ----
static float potSmooth[16], potApplied[16];
static bool  potSeen[16], potActive[16];
static uint32_t potMoveMs[16];

// Turn a 0..1 pot position into the parameter's real value
static void setParamFromNorm(int i, float v) {
  switch (i) {
    case P_CUTOFF:   pCutoff  = v; break;
    case P_RESO:     pReso    = v; break;
    case P_ENVMOD:   pEnvMod  = v; break;
    case P_DECAY:    pDecay   = v; break;
    case P_ACCENT:   pAccent  = v; break;
    case P_DRIVE:    pDrive   = v; break;
    case P_WAVE:     if (v > 0.6f) pSquare = true; else if (v < 0.4f) pSquare = false; break;   // 2-position with hysteresis
    case P_TEMPO: {
      if (extSync) break;                          // following MIDI clock: the pot has no say until the clock stops
      int b = 60 + (int)(v * 140.0f + 0.5f);
      bpm = b < 60 ? 60 : (b > 200 ? 200 : b);
    } break;
    case P_ECHOMIX:  pEchoMix = v; break;
    case P_REPEAT:   pRepeat  = v; break;
    case P_ECHOTIME: {
      int t = (int)(v * 6.0f);                     // 6 equal zones: 1/16 .. 1/2
      pEchoTime = t > 5 ? 5 : t;
    } break;
    case P_PING:     if (v > 0.6f) pPing = true; else if (v < 0.4f) pPing = false; break;
  }
}

static void potScan() {
  static int ch = -1;                    // channel currently selected on the mux (-1 = none yet)
  static uint32_t selUs = 0;             // when it was selected
  if ((POT_MASK & 0xFFFF) == 0) return;

  int cur = ch;
  if (cur >= 0) {
    if ((uint32_t)(micros() - selUs) < POT_SETTLE_US) return;   // mux output still settling: come back later

    // Read the selected channel: one throw-away sample, then average a batch
    analogRead(MUX_SIG);
    uint32_t sum = 0;
    for (int k = 0; k < POT_OVERSAMPLE; k++) sum += analogRead(MUX_SIG);
    float raw = (float)sum / (float)POT_OVERSAMPLE;
    float n = clamp01((raw - POT_LO) / (float)(POT_HI - POT_LO));

    if (cur < P_COUNT) {
      uint32_t nowMs = millis();
      if (!potSeen[cur]) {               // first reading: adopt the pot position at start-up
        potSeen[cur] = true;
        potSmooth[cur] = n;
        potApplied[cur] = n;
        setParamFromNorm(cur, n);
      } else {
        potSmooth[cur] += 0.35f * (n - potSmooth[cur]);
        float v = potSmooth[cur];
        float diff = fabsf(v - potApplied[cur]);
        // A resting pot needs a bigger change to "wake" than a moving one needs to keep tracking:
        // this stops ADC noise from registering as movement, yet still gives fine control while turning.
        float th = potActive[cur] ? 0.004f : 0.020f;
        if (diff >= th) {
          potApplied[cur] = v;
          potActive[cur] = true;
          potMoveMs[cur] = nowMs;
          float out = v;                 // snap to the ends so 0% and 100% are reachable
          if (v < 0.008f) out = 0.0f; else if (v > 0.992f) out = 1.0f;
          setParamFromNorm(cur, out);
          selParam = cur;                // highlight the parameter you just touched
          page = PG_SOUND;               // and show the sound page
        } else if (potActive[cur] && nowMs - potMoveMs[cur] > 500) {
          potActive[cur] = false;        // pot has been still for half a second: go back to idle
        }
      }
    }
  }

  // Select the next wired channel and start its settle timer
  int next = (cur + 1) & 15;
  int tries = 0;
  while (!(POT_MASK & (1u << next)) && tries++ < 16) next = (next + 1) & 15;
  digitalWrite(MUX_S0, next & 1);
  digitalWrite(MUX_S1, (next >> 1) & 1);
  digitalWrite(MUX_S2, (next >> 2) & 1);
  digitalWrite(MUX_S3, (next >> 3) & 1);
  ch = next;
  selUs = micros();
}

void uiTask(void *) {
  tft.init();
  tft.setRotation(LCD_ROTATION);
  tft.setBrightness(255);
  initColors();
  uiDrawAll();

  uint32_t lastDraw = 0;
  for (;;) {
    encPoll();
    buttonPoll();
    potScan();
    patMaintain();
    transportPoll();
    ledUpdate();
    editButtonsPoll();
    midiEditPoll();
    uint32_t now = millis();
    if (now - lastDraw >= 33) {          // ~30 fps
      lastDraw = now;
      uiRedraw();
    }
    vTaskDelay(1);
  }
}

// ---------------- Setup / loop (MIDI polling) ----------------
void setup() {
  evq = xQueueCreate(32, sizeof(Ev));
  editQ = xQueueCreate(16, sizeof(MidiEdit));

  atkCoef   = 1.0f - expf(-1.0f / (0.003f * FS));
  relCoef   = 1.0f - expf(-1.0f / (0.015f * FS));
  glideCoef = 1.0f - expf(-1.0f / (0.060f * FS));
  updateCoefs();

  Serial.begin(115200);   // raw MIDI bytes in (via Hairless on the PC)
  if (MIDI_DIN_RX >= 0) Serial1.begin(31250, SERIAL_8N1, MIDI_DIN_RX, -1, MIDI_DIN_INVERT != 0);   // DIN MIDI: 31250 baud, RX only

  // Echo delay lines in PSRAM (2 x 512 KB). If PSRAM is off in the Tools menu this fails,
  // the echo is bypassed and the echo parameters show "N/A" on screen.
  echoL = (float *)heap_caps_calloc(ECHO_LEN, sizeof(float), MALLOC_CAP_SPIRAM);
  echoR = (float *)heap_caps_calloc(ECHO_LEN, sizeof(float), MALLOC_CAP_SPIRAM);
  if (!echoL || !echoR) {
    if (echoL) heap_caps_free(echoL);
    if (echoR) heap_caps_free(echoR);
    echoL = echoR = NULL;
  }

  i2s_config_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = (int)FS;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 64;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = true;
  i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);

  i2s_pin_config_t pins;
  memset(&pins, 0, sizeof(pins));
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = PIN_BCK;
  pins.ws_io_num = PIN_WS;
  pins.data_out_num = PIN_DOUT;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  i2s_set_pin(I2S_NUM_0, &pins);

  patInitDefaults();              // empty patterns 2-16, empty chain
  patLoad();                      // restore the saved pattern from flash, if there is one
  pinMode(ENC_A, INPUT_PULLUP);
  pinMode(ENC_B, INPUT_PULLUP);
  pinMode(ENC_BTN, INPUT_PULLUP);
  pinMode(BTN_RUN, INPUT_PULLUP);
  pinMode(LED_RUN, OUTPUT);
  digitalWrite(LED_RUN, LOW);
  {
    const int editPins[5] = { BTN_ACC, BTN_SLIDE, BTN_TIE, BTN_STEP_PREV, BTN_STEP_NEXT };
    for (int i = 0; i < 5; i++) if (editPins[i] >= 0) pinMode(editPins[i], INPUT_PULLUP);
  }

  pinMode(MUX_S0, OUTPUT);
  pinMode(MUX_S1, OUTPUT);
  pinMode(MUX_S2, OUTPUT);
  pinMode(MUX_S3, OUTPUT);
  pinMode(MUX_SIG, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(MUX_SIG, ADC_11db);   // full 0-3.3V input range

  xTaskCreatePinnedToCore(audioTask, "audio", 8192, NULL, 5, NULL, 1);
  xTaskCreatePinnedToCore(uiTask, "ui", 8192, NULL, 2, NULL, 0);
}

void handleCC(uint8_t cc, uint8_t val) {
  float v = val / 127.0f;
  switch (cc) {
    case 74:  pCutoff = v; break;
    case 71:  pReso   = v; break;
    case 12:  pEnvMod = v; break;
    case 75:  pDecay  = v; break;
    case 73:  pAccent = v; break;
    case 15:  pDrive  = v; break;
    case 14:  pSquare = (val >= 64); break;
    case 91:  pEchoMix = v; break;
    case 92:  pRepeat  = v; break;
    case 93:  pEchoTime = (val * 6) / 128; break;   // 0..5
    case 94:  pPing = (val >= 64); break;
    case 123: { Ev e = { EV_ALLOFF, 0, 0 }; xQueueSend(evq, &e, 0); } break;
  }
}

void midiDispatch(uint8_t status, uint8_t d1, uint8_t d2) {
  uint8_t type = status & 0xF0;
  if (type == 0x90 && d2 > 0) {
    if (midiEditMode != 0 && editQ) {            // step entry / transpose: the note goes to the pattern editor
      MidiEdit me = { d1, d2 };
      xQueueSend(editQ, &me, 0);
    } else {
      Ev e = { EV_ON, d1, d2 };
      xQueueSend(evq, &e, 0);
    }
  } else if (type == 0x80 || (type == 0x90 && d2 == 0)) {
    Ev e = { EV_OFF, d1, 0 };
    xQueueSend(evq, &e, 0);
  } else if (type == 0xB0) {
    handleCC(d1, d2);
  }
}

// ---- MIDI clock: 24 pulses per quarter note, so every 6th pulse is one 16th-note step ----
// Steps are driven directly by the pulses (so they can never drift from the master). The tempo is
// measured from the pulse spacing and only used for note length, echo time and the beat LED.
static uint32_t clkLastUs = 0;        // when the last pulse arrived
static float    clkAvgUs = 0;         // smoothed pulse spacing
static int      clkCount = 0;         // steady pulses seen in a row
static uint32_t extPulse = 0;         // pulse counter; 0 = first pulse after MIDI Start
static bool     clkStartArmed = false;
static bool     clkTransportSeen = false;   // has this master ever sent MIDI Start / Stop?

static void midiClockPulse() {
#if MIDI_CLOCK_SYNC
  uint32_t now = micros();
  if (clkStartArmed) {                // MIDI Start just arrived: lock on this very pulse
    clkStartArmed = false;
    if (!extSync) {
      clkAvgUs = 2500000.0f / bpm;    // start from the tempo we already have
      clkCount = 0;
      extSync = true;
    }
  } else if (clkLastUs != 0) {
    uint32_t dt = now - clkLastUs;
    if (dt < 4000u || dt > 130000u) {
      clkCount = 0;                   // not a steady clock: start counting again
    } else {
      float d = (float)dt;
      if (clkAvgUs <= 0.0f) {
        clkAvgUs = d;
      } else {
        if (d < clkAvgUs * 0.6f) d = clkAvgUs * 0.6f;       // ignore wild outliers
        if (d > clkAvgUs * 1.6f) d = clkAvgUs * 1.6f;
        float a = (clkCount < 24) ? 1.0f / (float)(clkCount + 1) : (1.0f / 24.0f);
        clkAvgUs += (d - clkAvgUs) * a;
      }
      clkCount++;
      if (!extSync && clkCount >= 12) {                      // half a beat of steady clock: lock
        extSync = true;
        if (clockMode == CLK_EXT && !clkTransportSeen) {     // clock-only master: its clock running means "play"
          extPulse = 0;
          Ev e = { EV_CLK_START, 0, 0 };
          xQueueSend(evq, &e, 0);
        }
      }
    }
  }
  clkLastUs = now;
  if (extSync) {
    float tempo = 2500000.0f / clkAvgUs;
    if (tempo < 40.0f) tempo = 40.0f;
    if (tempo > 300.0f) tempo = 300.0f;
    bpm = tempo;
    if ((extPulse % 6) == 0) {
      Ev e = { EV_CLK_STEP, 0, 0 };
      xQueueSend(evq, &e, 0);
    }
    extPulse++;
  }
#endif
}

static void midiStart() {             // Start and Continue both restart from the top
#if MIDI_CLOCK_SYNC
  clkTransportSeen = true;
  extPulse = 0;
  clkStartArmed = true;
  Ev e = { EV_CLK_START, 0, 0 };
  xQueueSend(evq, &e, 0);
#endif
}

static void midiStop() {
#if MIDI_CLOCK_SYNC
  clkTransportSeen = true;
  clkStartArmed = false;
  Ev e = { EV_CLK_STOP, 0, 0 };
  xQueueSend(evq, &e, 0);
#endif
}

static void midiRealtime(uint8_t b) {
  if (clockMode == CLK_INT) return;   // internal clock selected: ignore clock, start and stop
  switch (b) {
    case 0xF8: midiClockPulse(); break;
    case 0xFA: case 0xFB: midiStart(); break;
    case 0xFC: midiStop(); break;
    default: break;                   // active sensing (FE), reset (FF): ignored
  }
}

// Raw MIDI byte parser with running status (one MidiParser per input)
void midiByte(MidiParser &m, uint8_t b) {
  if (b >= 0xF8) { midiRealtime(b); return; }   // realtime messages can arrive anywhere, even mid-message
  if (b & 0x80) {
    if (b >= 0xF0) { m.status = 0; return; }  // sysex etc, ignore
    m.status = b;
    m.have = 0;
    m.need = ((b & 0xF0) == 0xC0 || (b & 0xF0) == 0xD0) ? 1 : 2;
    return;
  }
  if (!m.status) return;
  if (m.have == 0) {
    m.d1 = b;
    if (m.need == 1) midiDispatch(m.status, m.d1, 0);
    else m.have = 1;
  } else {
    midiDispatch(m.status, m.d1, b);
    m.have = 0;
  }
}

static MidiParser midiUsb = { 0, 0, 0, 0 };   // USB serial (Hairless)
static MidiParser midiDin = { 0, 0, 0, 0 };   // 5-pin DIN via the opto

void loop() {
  while (Serial.available()) midiByte(midiUsb, (uint8_t)Serial.read());
  if (MIDI_DIN_RX >= 0) {
    while (Serial1.available()) midiByte(midiDin, (uint8_t)Serial1.read());
  }
#if MIDI_CLOCK_SYNC
  if (clockMode == CLK_INT && extSync) {            // switched to the internal clock: let go of the external one
    extSync = false;
    clkCount = 0;
    clkAvgUs = 0;
  }
  // No clock pulse for 0.3 s: the external clock has stopped.
  if (extSync && (uint32_t)(micros() - clkLastUs) > 300000u) {
    extSync = false;
    clkCount = 0;
    clkAvgUs = 0;
    if (clockMode == CLK_EXT) {                     // EXT: stop, and stay stopped
      Ev e = { EV_CLK_STOP, 0, 0 };
      xQueueSend(evq, &e, 0);
    }
    // AUTO: carry on with the internal clock at the last synced tempo (until the TEMPO pot is moved)
  }
#endif
  delay(1);
}
