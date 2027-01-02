/* SPDX-License-Identifier: GPL-3.0-only
 * Layout after BRAINIAC (MIT, see UPSTREAM.md): program, reverb and DMA buffer in
 * AXI memory, which the DMA can reach; everything else and the stack in DTCM,
 * which answers without waiting. What plays in every block runs from ITCM, which
 * does not wait either and needs no cache: drawing can no longer push the sound out
 * of it. start.S copies it there before anything else. The copy it came from (SPARE) is of no
 * use after that, so the reverb starts right behind .text and goes over it. A reset loads the
 * whole program again. A name that is missing here only runs slower. AXI stays within the 256 KB proven by the loader. */
ENTRY(reset)
MEMORY { AXI (rwx) : ORIGIN = 0x24000000, LENGTH = 0x20000
         SPARE (r)  : ORIGIN = 0x24020000, LENGTH = 0x1FFE0
         ITCM (rx)  : ORIGIN = 0x00000020, LENGTH = 0xFFE0
         DTCM (rw) : ORIGIN = 0x20000000, LENGTH = 0x20000 }
SECTIONS {
  .vectors : { KEEP(*(.vectors)) . = ALIGN(8); } > AXI
  .sound : { . = ALIGN(8); __sound_start = .;
             *(.text.bg_audio_irq .text.bg_audio_irq.*)
             *(.text.wind_half .text.wind_half.*)
             *(.text.bg_wind_run .text.bg_wind_run.*)
             *(.text.model_tick .text.model_tick.*)
             *(.text.panel_tick .text.panel_tick.*)
             *(.text.acid .text.acid.*)
             *(.text.bg_solid_tick .text.bg_solid_tick.*)
             *(.text.slow_sources .text.slow_sources.*)
             *(.text.pipe_tick .text.pipe_tick.*)
             *(.text.bg_vector_write .text.bg_vector_write.*)
             *(.text.wave_read .text.wave_read.*)
             *(.text.touch .text.touch.*)
             *(.text.flutter .text.flutter.*)
             *(.text.couple .text.couple.*)
             *(.text.wave_set .text.wave_set.*)
             *(.text.bonds_tick .text.bonds_tick.*)
             *(.text.settle .text.settle.*)
             *(.text.bg_fold_tick .text.bg_fold_tick.*)
             *(.text.bg_cross_tick .text.bg_cross_tick.*)
             *(.text.bg_sympathy_tick .text.bg_sympathy_tick.*)
             *(.text.ring .text.ring.*)
             *(.text.bg_crest_step .text.bg_crest_step.*)
             *(.text.bg_crest_slow .text.bg_crest_slow.*)
             *(.text.bg_crest_fold .text.bg_crest_fold.*)
             *(.text.bg_crest_knit .text.bg_crest_knit.*)
             *(.text.bg_crest_place .text.bg_crest_place.*)
             *(.text.bg_sine_q15 .text.bg_sine_q15.*)
             *(.text.pd_sine .text.pd_sine.*)
             *(.text.pd_odd .text.pd_odd.*)
             *(.text.ramp_next .text.ramp_next.*)
             *(.text.bg_resonator_band_tick .text.bg_resonator_band_tick.*)
             *(.text.between .text.between.*)
             *(.text.send .text.send.*)
             *(.text.partner .text.partner.*)
             *(.text.rotate .text.rotate.*)
             *(.text.pluck_tick .text.pluck_tick.*)
             *(.text.buzzing_bridge .text.buzzing_bridge.*)
             *(.text.voice_body .text.voice_body.*)
             *(.text.bg_critter_moves .text.bg_critter_moves.*)
             *(.text.bent_phase .text.bent_phase.*)
             *(.text.lowest .text.lowest.*)
             *(.text.bg_wind_knob_value .text.bg_wind_knob_value.*)
             *(.text.strain .text.strain.*)
             *(.text.apply_tuning .text.apply_tuning.*)
             *(.text.body_tune .text.body_tune.*)
             *(.text.breathe .text.breathe.*)
             *(.text.heads .text.heads.*)
             *(.text.elsewhere .text.elsewhere.*)
             *(.text.sieve .text.sieve.*)
             *(.text.key .text.key.*)
             *(.text.folded .text.folded.*)
             *(.text.again .text.again.*)
             *(.text.handed .text.handed.*)
             *(.text.radiation_vector .text.radiation_vector.*)
             *(.text.read_port .text.read_port.*)
             *(.text.coefficients .text.coefficients.*)
             *(.text.arrive .text.arrive.*)
             *(.text.sync_ratio .text.sync_ratio.*)
             *(.text.section_run .text.section_run.*)
             *(.text.hit .text.hit.*)
             *(.text.ahead .text.ahead.*)
             *(.text.steer .text.steer.*)
             *(.text.grid_lap .text.grid_lap.*)
             *(.text.grid_bend .text.grid_bend.*)
             *(.text.grid_pull .text.grid_pull.*)
             *(.text.jet .text.jet.*)
             *(.text.section_tick .text.section_tick.*)
             *(.text.macro_goals .text.macro_goals.*)
             . = ALIGN(8); __sound_end = .; } > ITCM AT> SPARE
  __sound_load = LOADADDR(.sound);
  .text : { . = ALIGN(8); *(.text*) *(.rodata*) *(.data*)
            . = ALIGN(4); } > AXI
  .axi ALIGN(ADDR(.text) + SIZEOF(.text), 32) (NOLOAD) : { __bss_start = .;
                    *(.bss.axi*) . = ALIGN(4); __bss_end = .; }
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); __fast_end = .; } > DTCM
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
  __stack_top = 0x20020000;
  ASSERT(LOADADDR(.sound) + SIZEOF(.sound) <= 0x2403FFE0, "program record too large")
  ASSERT(__bss_end <= 0x2403FFF0, "BSS exceeds reserved application region")
  ASSERT(__fast_end <= 0x2001C000, "too little room for the stack")
}
