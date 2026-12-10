# TB-303 Style Synth: User Guide

How to play it, program patterns, build songs and sync to MIDI clock.

## 1. Your controls at a glance

| Control | What it does |
|---|---|
| 12 pots | Shape the sound: filter, envelope, accent, drive, waveform, tempo and echo |
| RUN button (with LED) | Starts and stops the sequencer. The LED flashes on every beat |
| ACCENT, SLIDE, TIE buttons | Switch accent, slide or tie on the selected step |
| Encoder (turn and push) | Edits the sequencer: notes, patterns, lengths, chains |
| Optional step buttons | Move left and right between steps, or between chain slots on the SLOT and REPS fields. Hold to keep moving (if fitted) |
| Screen | Shows the sound controls or the sequencer |
| MIDI in (5-pin DIN and USB) | Play the synth from a keyboard, controller or computer, and lock its tempo to MIDI clock |

## 2. Switching on

The synth starts playing the selected pattern straight away, and the RUN LED flashes on each beat. Press RUN to stop and press it again to start. Turn any pot to change the sound while it plays.

The pots set the sound when the unit powers up, so the sound you hear is where the knobs are sitting. Sound settings are not stored. Patterns, chains and the mode are.

## 3. The sound pots

Turning a pot shows the sound page with that control highlighted. The pots are, in screen order:

| Control | What it does |
|---|---|
| CUTOFF | Brightness of the filter, 0 to 100% |
| RESO | Resonance, the squelch in the filter. High values give the classic acid sound |
| ENV MOD | How far the filter opens on each note |
| DECAY | How long the filter sweep takes to close |
| ACCENT | How strong accented notes are (louder and a harder sweep) |
| DRIVE | Distortion, from clean to overdriven |
| WAVE | Left half = saw, right half = square |
| TEMPO | 60 to 200 BPM. Ignored while the unit follows MIDI clock |
| ECHO MIX | Dry to echo: 0 is dry only, 100% is echo only, both at full around 50% |
| REPEAT | How many echoes follow. Low is a few, high is a long trail |
| ECHO TIME | The gap between echoes, locked to the tempo: 1/16, 1/8, 3/16, 1/4, 3/8 or 1/2 |
| PING-PONG | Left half = off, right half = echoes bounce left and right |

For the classic acid sound: high RESO, low CUTOFF, high ENV MOD, short DECAY, then sweep CUTOFF while the pattern plays.

## 4. Reading the screen

**Status bar (top):** a light that glows while a note sounds, the current note name, ACC and SLD lights, the pattern that is playing (such as A01), and the mode: PLAYING, MIDI or STOPPED. While the unit follows MIDI clock, EXT shows beside the title.

**Bottom:** a row of 16 small boxes shows the pattern with a yellow playhead. A red strip means accent, blue means slide, green means tie, and boxes that are dark have no note or are beyond the pattern's length. Below that is a level meter showing the output level.

**Two pages:** the sound page shows the 12 pots. The sequencer page shows the steps. Touching the encoder, or pressing ACCENT, SLIDE or TIE, opens the sequencer page (that first touch only opens it and changes nothing). Moving a pot returns you to the sound page.

## 5. Programming a pattern

Stop the sequencer first with RUN so you can hear each note as you enter it. Then touch the encoder to open the sequencer page.

The screen shows 16 steps in two rows. Each step shows its number, its note, and three small chips: A (accent), S (slide) and T (tie). The step with the yellow outline is the one you are editing. An amber step is the one currently playing.

**Enter a note:** with the NOTE field outlined, turn the encoder. One click is a semitone and a fast turn jumps an octave. The range is C1 to C7. Turn below C1 to make the step a rest. Turn up from a rest to bring back the last note you used.

**Enter notes from a MIDI keyboard:** with a step field selected (NOTE, ACC, SLD or TIE), play a note on your keyboard and it is written into the selected step. The cursor then moves on to the next step and wraps at the pattern length. A hard key press (velocity 100 or more) also sets accent on that step. If the sequencer is stopped, each note sounds so you can hear it. While this is active, the ST label turns green. The keyboard stays in this mode even when you turn a pot, so you can adjust the sound while you work, and a small KB STEP tag beside the title shows it is active. To play the synth live again, short-press the encoder to a field such as PAT.

**Move to another step:** hold the encoder button and turn. (Or use the step buttons if you have them.)

**Add expression:** press the buttons on the selected step.

- **ACCENT:** a louder note with a harder, shorter filter sweep.
- **SLIDE:** the pitch glides from this step into the next step's note, with no new attack.
- **TIE:** the step holds the previous note instead of playing a new one. Two tied steps sound like one long note. Entering a note on a tied step turns the tie off.

Press RUN to hear your pattern. Edits you make while it plays are heard live.

## 6. The encoder fields

On the sequencer page, the encoder edits whichever field is outlined. A short press of the encoder button moves to the next field. The fields are NOTE, PAT, LEN, MODE, TRN, SLOT, REPS and CLOCK (ACC, SLD and TIE are skipped because they have their own buttons).

| Field | Turn the encoder to | Hold + turn |
|---|---|---|
| NOTE | Set the pitch of the step | Move between steps |
| PAT | Choose a pattern (see section 7) | Copy the pattern into the next empty one |
| LEN | Set the pattern length, 1 to 16 steps | Move between steps |
| MODE | PATT (loop one pattern) or CHAIN | Move between steps |
| TRN | Transpose the whole pattern | Move between steps |
| SLOT | Set the pattern in a chain slot | Move between chain slots |
| REPS | Set how many times a chain slot plays | Move between chain slots |

**Step buttons:** if you have the optional step buttons, they move between steps, or between chain slots when the SLOT or REPS field is outlined. Hold one to keep moving.

**CLOCK field:** chooses where the tempo and start/stop come from: INT, EXT or AUTO. Turn the encoder to change it. See section 11.

## 7. Patterns

There are 64 patterns in four banks, named A01 to A16, B01 to B16, C01 to C16 and D01 to D16. Each has up to 16 steps.

- **Choose a pattern:** on the PAT field, turn the encoder. Turn fast to jump a whole bank. While playing, the new pattern starts at the end of the current loop so it stays in time.
- **Copy a pattern:** on the PAT field, hold the button and turn. This copies the pattern and its length into the next or previous pattern, but only if that one is empty. If it isn't empty, you simply move to it, so nothing is ever overwritten.
- **Shorter loops:** on the LEN field, set 1 to 16 steps. Steps beyond the length are dimmed and skipped, so you can make a 12-step or 7-step pattern.
- **Change the key:** on the TRN field, turn to transpose the whole pattern. One click is a semitone and a fast turn is an octave. The screen shows the total so far, such as TRN +5. It won't move if a note would leave the C1 to C7 range, so nothing is lost. From a MIDI keyboard, play a key while the TRN field is selected: middle C (MIDI note 60, called C3 on many keyboards) means no change from the key the pattern had when you entered the field, and each key above or below moves the pattern by that many semitones. Leaving the TRN field keeps the new key. The keyboard stays in transpose mode when you turn a pot, and the tag beside the title shows the amount so far, such as TRN +5.

## 8. Chains: building a song

A chain plays patterns one after another. It has 64 slots, and each slot holds a pattern and a repeat count.

1. Set the MODE field to CHAIN.
2. On the SLOT field, hold and turn (or press the step buttons) to pick a slot, then turn to choose its pattern. A new slot starts as the pattern you were just editing. Turning below A01 empties the slot.
3. On the REPS field, turn to set how many times that slot plays (1 to 16). A repeated slot shows as x2, x4 and so on in the chain strip.

The chain plays the slots in order, stops at the first empty slot, then loops back to the start. The strip along the bottom of the sequencer page shows 16 slots at a time, with a page number at the left. The amber slot is the one playing, and the strip follows it along.

Example: slot 1 A01 x4, slot 2 A02 x2, slot 3 A03 x1 is a 7-pass song using three slots. Set MODE back to PATT to loop a single pattern again.

## 9. Saving

Everything you program is saved automatically about 2 seconds after your last edit: all 64 patterns, their lengths, the chain, the repeat counts, the mode and the clock setting. It saves only while the sequencer is stopped and silent, so after editing, press RUN to stop and wait a moment. The sound pot settings are not saved.

## 10. Playing it from MIDI

Plug a keyboard or controller into the 5-pin MIDI socket, or send MIDI from a computer over USB.

- The synth is monophonic and listens on all channels.
- Play two notes overlapping to get a slide.
- A velocity of 100 or more gives an accent.
- The first note you play stops the sequencer and the status bar shows MIDI. Press RUN to start the sequencer again.

| CC | Control | CC | Control |
|---|---|---|---|
| 74 | Cutoff | 91 | Echo mix |
| 71 | Resonance | 92 | Repeat |
| 12 | Env mod | 93 | Echo time |
| 75 | Decay | 94 | Ping-pong |
| 73 | Accent amount | 14 | Waveform (64 or more = square) |
| 15 | Drive | 123 | All notes off |

Tempo has no CC. Set it with the TEMPO pot, or let it follow MIDI clock (next section). A pot only changes its setting when you move it, so a MIDI controller and the pots can share a control.

**Writing patterns from the keyboard:** on the sequencer page, a selected step field (NOTE, ACC, SLD or TIE) sends your keyboard's notes into the selected step instead of playing the synth, and the TRN field turns the keyboard into a transpose control (see sections 5 and 7). With any other field selected, or before you have opened the sequencer page, the keyboard plays the synth as usual. The keyboard keeps its job when you turn a pot, and a small tag beside the title shows what it is doing.

## 11. Following MIDI clock

Send MIDI clock into the 5-pin MIDI socket and the unit locks to your tempo after about half a beat. EXT appears beside the title, and the TEMPO cell shows EXT with the incoming BPM. Choose how the unit behaves with the CLOCK field on the sequencer page. The choice is saved with your patterns.

- **INT:** the unit ignores incoming clock, Start and Stop, and always uses the TEMPO pot.
- **EXT:** the unit follows the incoming clock only. When the clock stops, or a MIDI Stop arrives, it stops and stays stopped. If your keyboard sends only clock and no Start or Stop messages, the unit starts when the clock starts.
- **AUTO:** the unit follows the clock while it is there. If the clock disappears, it carries on playing on its own clock at the last synced tempo, until you move the TEMPO pot.

While it follows the clock:

- **Steps stay in time:** each step is triggered straight from the clock, so the unit cannot drift from your drum machine or DAW.
- **Start and Stop:** MIDI Start restarts the pattern or chain from step 1, and MIDI Stop stops it. MIDI Continue also restarts from step 1. The RUN button still works at any time.
- **TEMPO pot:** it is ignored while the unit follows the clock.
- **Echo and beat LED:** both follow the synced tempo automatically.

Clock sent over USB works too, but the 5-pin socket keeps tighter time. Use one input at a time. If your keyboard stops its clock without sending a MIDI Stop message, choose EXT so the unit stops with it.

## 12. Worked examples

**Write a bassline:** stop with RUN, touch the encoder, turn to set step 1, hold and turn to move to step 2, and so on. Add accents and slides with the buttons. Press RUN to hear it, then refine.

**Make a variation in another key:** on PAT, hold and turn to copy the pattern, go to TRN and turn up 5 clicks, then tweak a few notes.

**Odd-length loops:** set LEN to 12 for a pattern that repeats every 12 steps.

**Long notes:** use TIE to hold a note across steps, with a long DECAY so the filter keeps sweeping.

## 13. If something seems wrong

| Problem | What to try |
|---|---|
| No sound | Check the level meter at the bottom. If it moves, the synth is playing and the problem is in your audio connection. If it doesn't, press RUN to start the sequencer |
| Sequencer stopped after I played MIDI | That is normal. Press RUN |
| Changed pattern but it didn't switch | In PATT mode it switches at the end of the current loop |
| My pattern is gone after switching off | Stop with RUN and wait 2 seconds after the last edit before switching off |
| First press of a button did nothing | The first touch after using the pots only opens the sequencer page |
| ECHO MIX, REPEAT, ECHO TIME or PING-PONG show N/A | The echo memory isn't available. The synth otherwise works normally |
| A control changes by itself | One of the pot connections may be loose or unconnected |
| The TEMPO pot does nothing | The unit is following MIDI clock (EXT is showing). The pot works again once the clock has stopped |
| The sequencer started by itself from my DAW | MIDI Start from the DAW starts it. Press RUN to stop, or turn off transport messages in the DAW |
| The unit keeps playing after I stop my keyboard | Set CLOCK to EXT. In AUTO the unit carries on with its own clock when the external clock stops |
| The unit ignores my keyboard's clock | CLOCK may be set to INT. Set it to EXT or AUTO |
| My keyboard doesn't play the synth | A step field or TRN is selected, so the keyboard is editing the pattern. A tag beside the title (KB STEP or TRN) shows this. Short-press the encoder to a field such as PAT to play the synth live |

## 14. Limits

| | |
|---|---|
| Patterns | 64 (A01 to D16) |
| Steps per pattern | 1 to 16 |
| Chain slots | 64, each repeating 1 to 16 times |
| Note range | C1 to C7 |
| Tempo | 60 to 200 BPM (40 to 300 when following MIDI clock) |
