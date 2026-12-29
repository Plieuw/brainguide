# BrainGuide GUIDE-0.3-96K / SINE-0.1 engineering previews

Experimental STM32H750 RAM application for Behringer BRAINS, based on public
BRAINIAC hardware documentation. No physical-device test of BrainGuide.
Do not install until exact board compatibility and the complete, version-matched
original application + resource recovery pair have been confirmed. Installation
replaces external contents; the manufacturer loader and calibration EEPROM
are not intentionally modified. No original firmware is distributed.

GUIDE-0.3-96K: twenty reduced wind/string waveguide models, native 96 kHz
nominal synthesis and stereo DMA output, 400 MHz CPU clock with data cache. OUT 1 direct, OUT 2
first-order all-pass (frequency-dependent phase). Buttons cycle models
(left next, right previous); the ten indicators use separate bits for the two banks (physical color unverified).
Both buttons together retrigger; staggered release is ignored.
Each model has its own fixed default pitch. No calibrated V/OCT, trigger,
knobs, external CV or OLED driver yet. Digital output is conservatively scaled;
analog levels, real panel behavior, CPU deadline margin and sound realism
require hardware/listening validation.

SINE-0.1 remains an independent baseline via make firmware-sine:
one fixed 440 Hz nominal sine, all-pass phase-stereo and static DMA.
