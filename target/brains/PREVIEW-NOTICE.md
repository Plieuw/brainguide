# BrainGuide SINE-0.1 all-pass phase-stereo preview

This is an experimental STM32H750 RAM application for Behringer BRAINS,
based on public, community-tested BRAINIAC hardware documentation. It has
not been tested on the user's particular device. The two BIN files form an
offline candidate pair; they are not an official Behringer update.

Do not install this preview until exact board compatibility and a complete,
version-matched stock application + resource recovery package are confirmed.
The data record intentionally contains no stock resources. A real update
would replace existing application/resources and could require restoration.
No bootloader replacement, calibration write, or hardware installation is
implemented here.

Expected outputs: both ~439.918 Hz, OUT 1 dry and OUT 2 through a first-order
all-pass with approximately -90 degrees relative phase at the default nominal
440 Hz corner. Equal -20.8 dBFS digital peaks.
No UI, button handling, CV controls or display. Analog level is not measured.
