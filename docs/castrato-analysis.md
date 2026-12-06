# Castrato: what the 1904 recording measures like

The **Castrato** section was tuned against a signal analysis of Alessandro Moreschi's *Ave Maria* (recorded 1904, the only
recordings of a castrato singer). The source was a cleaned digital transfer (Ogg Vorbis, 44.1 kHz, 3 min 08 s). Nobody
listened to it for this: everything below comes from measurements (spectrum, levels, pitch tracking, impulse counting),
so read it as a description of the transfer, not of the original disc.

## Bandwidth: the acoustic horn

Long-term spectrum of the voiced parts, in 1/3 octaves, relative to the loudest band:

| Hz | 100 | 150 | 200 | 300 | 400 | 500 | 630 | **800** | 1k | 1.25k | 1.6k | 2k | 2.5k | 3.15k | 4k | 5k | 6.3k | 8k |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| dB | −47 | −37 | −34 | −19 | −14 | −11 | −6 | **0** | −8 | −13 | −16 | −22 | −26 | −30 | −43 | −78 | −81 | −92 |

- Peak around **800 Hz**; the −10 dB band is about **470–1340 Hz**, the −20 dB band **280–2060 Hz**.
- Almost nothing below ~200 Hz, a steep fall above ~3 kHz and a **near brick wall between 4 and 5 kHz**.
- Spectral centroid: about 870 Hz.

Castrato's **Horn**: 4-pole high-pass (60–250 Hz), resonances at 820 Hz and 2.3 kHz, soft "soundbox" saturation, then an
8-pole low-pass (12 kHz down to 3.4 kHz; 4.5 kHz at the default 70%). Horn also folds the stereo image towards mono.

## Surface noise

- Voice to noise floor: about **20 dB** (frame levels: 5th percentile −31 dBFS, 95th −11 dBFS).
- The noise floor falls about 24 dB per octave between 2 and 8 kHz (it went through the same horn).
- Clicks: about **3.4 per second** that stand well out of the signal (12× the median sample-to-sample change), ~16 per
  second smaller ones. The transfer is "cleaned", so the original disc was noisier.

Castrato's **Hiss** and **Scratch**: band-limited hiss that swells a little with each turn, random clicks (up to about 17 per
second at full Scratch), rarer low pops, and a groove tick once per revolution at 78 rpm (every 0.77 s). The noise goes
through the horn too, and at the default settings it sits about 20 dB under a −6 dBFS vocal.

## Pitch, vibrato and wow

- Sustained notes: about 330–860 Hz (E4 to A5), median ~575 Hz. Over the whole track: 2nd–98th percentile
  146–822 Hz.
- Vibrato: **5.3 Hz** (5.1–5.6), about **±45 cents**. That's the singer, so Castrato leaves vibrato to the performer.
- Slow pitch wander under 4 Hz on held notes: about 8 cents rms (turntable speed plus the singer).

Castrato's **Wow**: a 1.3 Hz (78 rpm) off-centre wobble plus a slow random drift and a little 7 Hz flutter, up to about
±20 cents at full.

## The ethereal part

Not measured, designed: **Shift** raises the voice (the formants rise about 30% as much, so it stays an adult voice),
and **Halo** adds two slowly drifting doubles 17–23 ms behind the voice plus a shimmer reverb (4-line FDN, RT60 ~4.5 s)
with an octave-up granular pitch shifter in its feedback path, so the tail climbs and fades.

## Check it yourself

`possessed_render_castrato out_dir` runs the checks (bit-identical when off, pitch accuracy at +7 and +12 st, horn
band-limits, noise level, wow depth, switching clicks, preset levels) and renders demo WAVs.
