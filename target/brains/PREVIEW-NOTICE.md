# BrainGuide GUIDE-0.6-acoustic-dev / SINE-0.1 engineering previews

Experimental STM32H750 RAM application for Behringer BRAINS, based on public
BRAINIAC hardware documentation. No physical-device test of BrainGuide.
Do not install until exact board compatibility and the complete, version-matched
original application + resource recovery pair have been confirmed. Installation
replaces external contents; the manufacturer loader and calibration EEPROM
are not intentionally modified. No original firmware is distributed.

GUIDE-0.6-acoustic-dev: twenty reduced wind/string waveguide models, 48 kHz nominal synthesis,
2x interpolation to the nominal 96 kHz stereo DMA output. OUT 1 direct, OUT 2
first-order all-pass (frequency-dependent phase). BANK toggles the two banks, preserving the slot; MODEL advances in the selected
bank. The ten indicators use separate bits for the two banks (physical color
unverified). Exactly one active model uses one shared sample arena and 3–5
internal waveguide resonators. Switching fades to zero before reconfiguration.
Both buttons together retrigger; staggered release is ignored.
Each model has its own fixed default pitch. No calibrated V/OCT, trigger,
knobs or external CV yet. The OLED driver is included but untested. Digital output is conservatively scaled;
analog levels, real panel behavior, CPU deadline margin and sound realism
require hardware/listening validation. The CPU runs at 400 MHz with data cache on,
using BRAINIAC's register sequence; that combination is untested in BrainGuide.

SINE-0.1 remains an independent baseline via make firmware-sine:
one fixed 440 Hz nominal sine, all-pass phase-stereo and static DMA.

Development branch: phase-continuous glide and smoothed timbre exist in the
portable DSP interface, not yet controlled from the hardware panel. The public
main branch stays at GUIDE-0.3 until independently reviewed.
