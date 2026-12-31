# Possessed: Vocal Destruction

A Castle Danger Music Company insert effect (VST3 / AU, built with JUCE). It turns a recorded vocal into demons, possessed children, ghosts and worse. Put it on a vocal track, pick a preset, then shape it like a synth.

## Layout
The plugin is laid out in three labelled sections, top to bottom. Hover any control for a one-line explanation.

1. **Sounds**: the voice characters (Demon, Legion, Castrato, Hell Spawn, War Zone, Tongues, Banshee, Swarm), each with its own 0–100% blend fader. Mix any of them. Click a sound to edit it; the ring around the crest shows the blend.
2. **Effects**: the building blocks every sound runs through. Shape the voice, dirty it, put it in a room.
3. **Sequencer**: the 16-step, eight-lane step sequencer, Repeat, and In / Out (levels).

## Sounds (top)
| Section | What it does |
|---|---|
| **Demon** | **Growl**: zero-crossing sub-octave dividers, one and then two octaves down. **Rasp**: jittered vocal-fry pulses and rough modulation. **Spirits**: the voice without its chest, edged with a 12-band vocoder whisper that follows the words and shuts when you stop, then six out-of-tune muttering spirits (drifting delays 70–860 ms, random swells, panned wide, dark feedback for a lingering tail) scatter it around you |
| **Legion** | A chanting choir of the damned ("we are many"), voiced on a low Latin demon-chant recording. **Voices** brings in five out-of-tune singers first, then a low choir an octave down, then a voice a fifth above (parallel organum). Each singer is a grain pitch shifter with its own detune, slow pitch and loudness drift, late entry and tone; the low end stays centred while the choir fills the sides. **Spread** sets how out of tune, how ragged and how wide they are. Loudness stays the same as you turn it up. The **Legion** preset pairs it with a ~4.6 s cathedral tail |
| **Castrato** | Your voice trapped on a scratchy early-1900s Victrola record, pitched up and haunting. **Shift** raises the voice (−12 to +24 st, formants follow at about a third so it stays an adult voice), **Halo** adds drifting choir doubles and an octave-up shimmer reverb, **Horn** band-limits it like an acoustic gramophone horn (resonance near 800 Hz, steep wall above ~4.5 kHz), **Scratch** adds clicks, pops and a once-per-turn groove tick, **Hiss** adds shellac surface noise, **Wow** adds 78 rpm turntable wow and flutter. Tuned from a signal analysis of Alessandro Moreschi's 1904 *Ave Maria* (see [docs/castrato-analysis.md](docs/castrato-analysis.md)) |
| **Hell Spawn** | A possessed child in one section. **Child** lifts the voice's pitch and formant toward a child (0 to +12 st, for an adult singer; 0 for a real child). **Demon** takes over the Layer voice as an octave-down twin with the formant pushed up (an unnatural throat), plus a 45 Hz parallel ring mod and light tape glue. **Air**: the voice above ~2.5 kHz, levelled hard, with breath noise, split into two drifting Haas delays around the head. **Poltergeist**: a reverse-reverb swell into each word (real-time convolution with a time-reversed dark hall, which is what reverse → reverb → reverse does offline). **Dark** rolls the reverb/delay tails off toward ~2.5 kHz. The menu picks **Lookahead** (adds 0.6 s of reported latency so the swell starts before each word, for mixing) or **Live** (no added latency, the swell rises behind each word) |
| **War Zone** | The voice over a battlefield field radio. Combat ambience (distant explosions, muffled gunfire, helicopter passes, wind) is mixed under the voice, then 10:1 compression, a 24 dB/oct 450 Hz – 3 kHz band with a +8 dB nasal bell, overdrive and hard clipping, and a squelch gate that chops between words. Keyed by your voice: a push-to-talk click and noise burst land just *before* the first word (it reads ahead into the plugin's latency), carrier static swells under the voice, and a squelch tail ("chhh-k") closes each transmission. **Squelch**, **Crunch**, **Static**, **Combat**, **Dropout** (bad-reception mutes, stutters and garble), **PTT** menu (Click + Tail, Tail Only, Off). Every sound is synthesized in the plugin: no samples |
| **Tongues** | The voice is cut into its own syllables as you sing and spoken back shuffled, some of them backwards. **Scramble**, **Reverse**, **Speed** (3–16 syllables a second) |
| **Banshee** | Notes that are loud for the performance set off a driven, pitched-up shriek that climbs while you hold them and rings on afterwards. **Wail** (up to two octaves), **Shriek**, **Tremble** |
| **Swarm** | Up to 28 detuned insects tuned to the note being sung, shaped by a 16-band vocoder so the words survive. **Density**, **Buzz**, **Scatter** |

**Blending:** Castrato and Hell Spawn shift pitch, so at a partial blend the spectral engine runs separate shifted and unshifted copies of the voice and crossfades them; a half-blended sound is a mix of in-tune voices. Settings from before 2.0 load with each sound at 100% or 0%, and render the same as they did.

## Effects (middle)
| Section | What it does |
|---|---|
| **Voice** | Phase-vocoder **Pitch** shift (±24 st) with independent **Formant** shift (±12 st, cepstral envelope). Low formants give a huge throat, high formants give a small child. **Whisper** scrambles the phase so the voice turns into a breathy, pitchless whisper |
| **Second Voice** | A second voice from the same analysis, with its own pitch, formant and level. Use it for a demon an octave below or a ghost an octave above |
| **Ring Mod** | Metallic, inhuman sidebands (5 Hz – 2 kHz) |
| **Distort** | Tube, Fuzz, Bitcrush, Radio (band-limited, clipped, crackling), or Saturate (warm tape-style grit that keeps the words clear) |
| **Filter** | Low-, band- or high-pass resonant filter |
| **Wobble** | Seasick tape warble and flutter |
| **Backwards Echo** | (Labelled Reverse before 1.8.) Short slices of the voice played backwards as echoes after each word. **Mix**, **Length**. Not a reverb: for that, use the Reverb's **Reverse** switch |
| **Delay** | Four types: **Digital** (clean), **Ping-Pong**, **Analog** (darker, saturating repeats with clock drift), **Tape** (wow and flutter, warm and degrading) |
| **Reverb** | **Type** menu: **Classic** (the original 8-line FDN, tails up to ~14 s; saved songs keep it), or five convolution rooms made inside the plugin (no sample files): **Cathedral** (huge dark stone, slow bloom, ~4.5 s), **Crypt** (small stone vault, hard close reflections), **Iron Plate** (instant, bright, ringing), **Sewer Pipe** (iron tunnel, flutter echoes, hollow metallic ring), **Coffin** (tiny, boxy wooden box). Each room is stereo noise shaped partition by partition plus stamped early reflections, run through a uniform partitioned FFT convolver; **Size** is a per-partition decay, so it never rebuilds the response. **Reverse** switch: a true reverse reverb (the voice convolved with the room's response played backwards) that swells up into each word and stops as the word lands; it adds 1.2 s of reported latency so it can hear the word coming |
| **Lo-Fi** | Global, applied to the whole output: **Degrade** narrows the bandwidth, adds wobble and saturation, then crushes the bits and sample rate as you turn it up. **Noise** adds tape hiss and crackle |

## Sequencer (bottom)
The bottom row holds the **Step Sequencer**, **Repeat** and **In / Out**. The ON switches are normal plugin parameters, so you can automate them to hit an effect on an exact word or beat. Factory presets leave the Sequencer alone, so a pattern you've programmed survives preset browsing. User presets save it. (Tape Stop, Freeze and Pitch Dive were removed in 1.11; old songs and presets that used them still load and skip those settings.)

| Effect | What it does |
|---|---|
| **Step Sequencer** | 16 steps locked to your song's tempo with eight lanes on the same steps, edited one lane at a time (click a tab, click or drag across the steps; double-click or right-click resets a step, **Clear** resets the lane). **Gate**: lit steps cut the volume (the stutter). **Pan**: bounce the voice between the speakers. **Filter**: a resonant low-pass per step for talking sweeps. **Pitch**: ±12 semitones per step. **Sound**: hand a step to Demon, Legion, Castrato, Hell Spawn, War Zone, Tongues, Banshee, Swarm or Clean. **Chance**: how likely a step is to fire. **Ratchet**: retrigger the step 2–4 times. **Reverse**: play the moment before the step backwards. **Rate** = step length (1/4 to 1/32, 1/8T, 1/16T), **Steps** = pattern length, **Depth** = gate depth, **Smooth** = gate/pan/filter edge softness, **Swing** = shuffle (≈67 % = triplet), **Tails** = delay and reverb ring through the gate cuts |
| **Repeat** | The classic "s-s-s-stutter": grabs a tempo-synced slice (1/4 to 1/64) the moment you switch it on and loops it. **Drop** shifts the pitch each repeat (negative = sinking and dying, positive = rising panic) |
| **In / Out** | Input gain, Dry/Wet, Output, meters |

The grid is offset for the plugin's latency, so every lane lands exactly on your song's beats. When the DAW is stopped, it free-runs at the session tempo. Chance rolls are tied to the song position, so a bounce renders the same way every time. Every switch and step edge is crossfaded to avoid clicks.

The voice engine auto-matches loudness, so pitch, formant and whisper changes don't make the level jump. Latency is 2048 samples at 44.1/48 kHz (4096 above 60 kHz) and is reported to the host for delay compensation. Hell Spawn in Lookahead mode adds 0.6 s while it's on, and the Reverb's Reverse switch 1.2 s; the plugin reports the new latency when it changes.

**32 factory presets, grouped by the sound they're built on:**
- Init (Clean)
- **Demon:** Demon, Hellhound, Possessed, Behind You, The Haunting, Old Witch, Wendigo, Pure Evil
- **Legion:** Legion, Cult Chant, The Entity, The Drowned, The Summoning
- **Castrato:** Castrato, Gramophone Seraph, Siren of the Dead, Found Footage
- **Hell Spawn:** Hell Spawn, Lizzy's Playhouse, Ventriloquist Dummy
- **War Zone:** War Zone, Last Transmission, Static From Beyond
- **Tongues:** Tongues, Exorcism
- **Banshee:** Banshee, Widow's Wail
- **Swarm:** Swarm, Beelzebub
- **Blends:** Unholy Choir, The Asylum

Every preset is level-matched and tuned so the words still come through. Changing presets keeps your Input gain.

**Your own presets:** dial in a sound and click **Save Preset...**, then type a name. Saved presets show up under **User Presets** in the preset menu (and in the < > arrows) in every project and every DAW. **Delete** removes the selected user preset, and **Open** opens the presets folder in Finder or Explorer. Presets saved by any older version load fully (controls added since go back to their defaults), and picking the preset that's already showing reloads it. They're stored as small `.possessed` files you can back up or share:
- macOS: `~/Library/Application Support/Castle Danger/Possessed/Presets/`
- Windows: `%APPDATA%\Castle Danger\Possessed\Presets\`

The crest glows with the signal. The window resizes from its bottom right corner, and each song remembers its size.

## Installer (macOS)
Possessed has its own installer, separate from the Castle Danger Mix System installer. CI builds
`Possessed-v<version>-macOS-installer.pkg` on every push to `main`, installs it on the CI Mac to check it, and publishes it
next to the zip on the `downloads-macos` branch. To build it yourself after a Release build: `bash installer/mac/build.sh`.

What it installs: `Possessed.vst3` to `/Library/Audio/Plug-Ins/VST3`, `Possessed.component` to `/Library/Audio/Plug-Ins/Components`,
and the guides to `/Applications/Castle Danger Music Company/Guides`. There is no standalone app. It clears the
quarantine flag, resets the Audio Unit cache, and moves a hand-installed copy in `~/Library/Audio/Plug-Ins` aside so the DAW
doesn't see two. It is unsigned until the Apple Developer ID secrets (the same ones the Mix System installer uses) are added
to this repo, so the first open needs **System Settings > Privacy & Security > Open Anyway**.

## Installer (Windows)
CI also builds an unsigned `Possessed-v<version>-Windows-installer.exe` (Inno Setup, script in `installer/windows/`) on every
push to `main`, installs and uninstalls it on the Windows runner to check it, and publishes it next to the zip on the
`downloads-windows` branch. It puts `Possessed.vst3` in `C:\Program Files\Common Files\VST3` (replacing an older copy there)
and the guides in `C:\Program Files\Castle Danger Music Company\Guides`, with an uninstaller under Settings > Apps.
It isn't code-signed, so SmartScreen asks for **More info > Run anyway** the first time.
To build it yourself after a Release build on Windows: `pwsh installer/windows/build.ps1` (needs Inno Setup 6).

## Building
Requirements: CMake 3.22+, Git, and a C++17 compiler (Xcode on macOS, Visual Studio 2022 on Windows). JUCE is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Possessed_VST3   # add Possessed_AU on macOS
```
Output goes to `build/Possessed_artefacts/Release/`. See `readme.txt` for installing by hand.

**No compiler?** The GitHub Actions workflow (`.github/workflows/build.yml`) builds macOS and Windows versions on every push. Download them from the run's Artifacts on the Actions tab.

## Offline DSP test
`Source/PossessedEngine.h` and `Source/Presets.h` don't depend on JUCE.

```bash
cmake --build build --target possessed_render
./build/possessed_render out_dir [your_vocal.wav]
```
This checks pitch accuracy, neutral transparency, NaNs, levels and a clarity score, then renders every preset to WAV. `possessed_render_castrato out_dir` tests Castrato (bit-identical when off, pitch accuracy, horn band-limits, surface-noise level, wow depth, clicks when switching, preset levels) and renders demos. `possessed_render_fx out_dir` tests the Sequencer (gate timing, repeat loop accuracy, pan, pitch, filter, ratchet, reverse, chance and swing lanes, clicks, random switching) and renders demos. Pass a 16-bit WAV of your own voice to hear the presets on it. `possessed_render_warzone out_dir [voice.f32]` checks WAR ZONE (PTT click lands before the first word, receiver mutes between transmissions, radio band, clean switch-off) and renders a demo. `possessed_render_reverb out_dir` checks every reverb room (loudness against Classic, tail length following Size, no blow-ups when switching) and the Reverse reverb (reported latency, swell before each word, silence after it, Hell Spawn's swell still lined up) and renders demos.

## Update checker

When the plugin window opens, the plugin checks <https://castledangermusic.com/wp-content/uploads/cdm/plugin-versions.json> on a background thread (at most once a day, shared by every Castle Danger plugin on the computer). If that file lists a newer version for this plugin, a small **UPDATE** lamp appears on the Castle Danger plate; clicking it opens the download page on castledangermusic.com. The plugin never downloads or installs anything, and stays silent when offline. The code is `Source/CDUpdate.h`, identical in every Castle Danger plugin.

**Releasing:** after a new build is downloadable on the site, raise this plugin's `version` in `wp-content/uploads/cdm/plugin-versions.json` on the site (CD Connect `write_file`). Don't raise it before the download is live, or users will be sent to the old build.

To turn the check off on a machine, create an empty file named `no-update-check` in `~/Library/Application Support/Castle Danger/` (macOS) or `%APPDATA%\Castle Danger\` (Windows).
