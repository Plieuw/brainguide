# BRAINS front panel — BrainGuide control contract (research)
 
The current knob design is in [front-panel.md](front-panel.md); it replaces the
HARMONICS, TIMBRE, MORPH and FM rows below. The pin evidence still applies.

## One instrument at a time
The twenty models are a catalog, not twenty simultaneous voices. A single
`bg_wind` instance owns a single 4096-sample arena, subdivided into 3–5
resonating paths for the selected instrument. Model switching fades out,
reconfigures the arena, and fades in. There is no two-model crossfade or
ensemble mode. BANK selects winds/strings, MODEL advances the ten slots in
that bank. Both together retrigger the preview. Only one indicator is
selected at a time; the physical color and LED electrical behavior remain
to be verified.

## Sources and evidence
- Manufacturer [BRAINS Quick Start Guide, pp. 14–15](https://cdn-media.empowertribe.com/278b4e3cd5b94c6aab7156879d84c838/QSG_BE_0720-ABP_BRAINS_WW.pdf)
  documents the panel controls, model/bank indicators, external MODEL CV,
  TRIG sample-and-hold of MODEL CV, pitch and modulation inputs.
  The current stock guide describes 24 models/three bank colors; BrainGuide
  intentionally uses two banks of ten, not the stock model catalog.
- Community [BRAINIAC wiring reference](https://github.com/nzimas/brainiac/blob/09b0ea7004bf3344ddaf422cd2f41ba635fb05b1/docs/wiring.md)
  and [implementation](https://github.com/nzimas/brainiac/blob/09b0ea7004bf3344ddaf422cd2f41ba635fb05b1/firmware/brains/main.c)
  identify the candidate pin map below. They are not a manufacturer's
  schematic and do not establish this particular module's board revision,
  analog transfer functions, calibration or timing.

| Control | Proposed behavior | Community pin evidence |
| --- | --- | --- |
| BANK / MODEL | Toggle bank preserving slot / next slot | PD10 / PD9, active low |
| Indicators | One active model | PE12 clock, PE6 data, PE4 latch |
| MODEL CV | Quantized instrument offset; TRIG latches selection | PA4 ADC1 ch18 |
| FREQ | Base pitch / transpose | PA2 ADC1 ch14 |
| V/OCT | Calibrated exponential pitch | PA5 ADC2 ch19 |
| HARMONICS | Coupling-angle spread | PC2_C ADC3 ch0 |
| HARMONICS CV | Modulate coupling spread | PA6 ADC1 ch3 |
| TIMBRE | Damping, excitation color / pluck position | PC0 ADC1 ch10 |
| TIMBRE CV level / CV | Signed modulation depth / input | PC1 ADC1 ch11 / PC5 ADC1 ch8 |
| MORPH | Master loop feedback; model-specific character | PA0 ADC1 ch16 |
| MORPH CV level / CV | Signed modulation depth / input | PA1 ADC1 ch17 / PA7 ADC1 ch7 |
| FM level / CV | Pitch modulation, rate/response to be measured | PA3 ADC1 ch15 / PC4 ADC1 ch4 |
| LEVEL | Pressure / bow force / pluck strength | PB0 ADC1 ch9 |
| TRIG | Attack, gate with sustained models, model-CV latch | PB1 ADC1 ch5 |
| OUT1 / OUT2 | Direct / all-pass phase response | existing stereo I2S DMA adapter |
| OLED | Selected instrument name and waveform later | PB13 clock, PB15 data, PB12 CS, PB14 D/C, PD8 reset |

Only the digital button/indicator logic and audio adapter are part of the
current preview. No ADC, jack-detect, OLED or EEPROM operations are added.

## Future selection implementation
One authoritative model id (0–19). BANK and MODEL determine a manual anchor.
Proposed MODEL CV mapping is a signed quantized offset around that anchor,
wrapping through the catalog, with hysteresis; calibrated zero must preserve
the manual model. No raw ADC voltage thresholds are specified: the community
jack-detection list identifies TRIG, LEVEL, TIMBRE, FM and MORPH, but does not
establish MODEL jack presence detection. The offset mapping is therefore a
proposal, subject to measured neutral/unpatched behavior. With TRIG patched,
latch a candidate model on rising edge, then apply the attack to the new
instrument after the muted model switch. Without TRIG, debounce a changed
quantized candidate before switching. Blown/bowed models sustain while gated;
plucked models respond to onset. Preserve manual pitch and continuous controls
across a model switch once calibrated input is available. The preview
currently uses a fixed default pitch per model.

Next hardware-integration phase: validate board identity, recovery and read-only
ADC evidence; characterize control ranges and jack detection, then implement
the normalized control mapping and regression tests (incl. boundary jitter and
simultaneous trigger/model change). Do not write to calibration EEPROM. No
flash approval, real-time CPU budget or verified analog transfer function
is claimed.
