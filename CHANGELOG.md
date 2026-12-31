# Changelog

What changed in each release of Possessed. castledangermusic.com reads this file: when a new installer goes up on the Possessed page, the section for its version appears in the Change log box there, usually within the hour.

- One `## VERSION - YYYY-MM-DD` heading per release, newest first. VERSION must match the installer's file name (Possessed-v2.0.0-macOS-installer.zip).
- Under it, a few plain-language lines a musician would care about, one `- ` bullet each.
- No build, CI or code chores, and nothing that isn't public yet.

## 2.0.1 - 2026-12-31
- The preset menu works every time. In 2.0.0 it opened once and then stayed shut until you reopened the window.
- Picking a preset now opens the knobs of the sound it's built on. Before, the panel stayed on the last sound you clicked, so it looked like the preset hadn't changed anything.
- Demon no longer sounds like static. The Spirits knob used to be mostly hiss on a real vocal; now the ghosts mutter with your own voice, with just a breath around it, and go quiet when you do. Presets and songs that use Spirits will sound cleaner.

## 2.0.0 - 2026-12-30
- Blend the sounds: every sound now has its own fader, so you can mix any of them in any amount. The ring around the crest shows the blend.
- Three new sounds: Tongues shuffles and reverses your syllables, Banshee throws a rising shriek out of your loud notes, and Swarm rebuilds your voice out of buzzing insects. They're in the step sequencer's Sound lane too.
- A new look: midnight blue, silver and the Castle Danger crest, with a ring color for every sound and effect. Drag the corner to resize the window.
- Eight new presets: Tongues, Exorcism, Banshee, Widow's Wail, Swarm, Beelzebub, Unholy Choir and The Asylum.
- Your saved songs and presets keep their sound. If a song automates a sound's old on/off switch and was saved with that sound off, raise its fader once.

## 1.11.1 - 2026-12-09
- Your preset stays put: reopening a saved song no longer jumps Possessed back to an old preset, and your DAW can no longer switch presets on its own when playback starts.
- Presets now change only from Possessed's own preset menu or when a saved session loads.
