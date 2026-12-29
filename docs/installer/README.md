# BrainGuide browser installer

The page is deliberately a single-purpose static interface, no accounts or server.
Firmware files are built and validated by Actions, staged by `tools/stage_site.py`,
and published to GitHub Pages with a SHA-256 manifest. Original files selected
by the user never leave the browser. The official SynthTribe recovery link is
always available.

The current stock 1.0.3 program hash is unknown. Both web-write controls are
therefore disabled, including when a file of the expected length is selected.
The manifest is fail-closed; do not approve a release based only on file length,
structure or a successful CI build. Verify the manufacturer source, model and
both stock hashes first; document how the complete recovery pair was validated,
then confirm device compatibility before approving a test release. No stock
firmware is included or redistributed.

The serial implementation follows the publicly documented BRAINS loader protocol
at the fixed resource/application addresses, requiring the exact loader and chip
responses before erase. Reference: [BRAINIAC browser protocol](https://github.com/nzimas/brainiac/blob/main/docs/js/brainsota.js)
(MIT; attribution to Nuno Zimas and rj1804/brainsoup). This implementation is
independently written; mock tests check the message flow, ranges and fail-closed
release policy. Browser/physical hardware transfer has not been validated.
