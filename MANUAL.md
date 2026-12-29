# Japan Time user manual

Version 1.1.2, by wavRely

![The faceplate](docs/faceplate.png)

1. [What it does](#what-it-does)
2. [Installing](#installing)
3. [Quick start](#quick-start)
4. [The faceplate](#the-faceplate)
5. [Behind the emblem](#behind-the-emblem)
6. [The starting point](#the-starting-point)
7. [Using it on a master and in a mix](#using-it-on-a-master-and-in-a-mix)
8. [Sessions, automation and formats](#sessions-automation-and-formats)
9. [Troubleshooting](#troubleshooting)
10. [How it works](#how-it-works)
11. [What is documented, inferred and designed](#what-is-documented-inferred-and-designed)
12. [Which rubidium?](#which-rubidium)
13. [The evidence for hearing any of this](#the-evidence-for-hearing-any-of-this)
14. [Version history](#version-history)

## What it does

Japan Time is modelled on what engineers report hearing when an Abendrot Everest 701 master clock feeds their system: a more
solid low end, a firmer centre and cleaner, more direct sides. It is an independent plugin, not made or endorsed by Abendrot.

It has two parts:

- **The clock**, simulated from published phase noise. At its real level it changes the signal by about -140 dBFS, which is inaudible.
- **The voicing**, which is what you hear. It was designed by ear and measurement and has never been compared with a real 701.

It does not re-clock your converters. No plugin can, because plugins only see samples.

## Installing

| System | Copy | To |
|---|---|---|
| Windows, Pyramix | the whole `Japan Time.vst3` folder | `C:\Program Files\Common Files\VST3` |
| Windows, CLAP | `Japan Time.clap` | `C:\Program Files\Common Files\CLAP` |
| Linux | `.vst3`, `.clap`, `.lv2` | `~/.vst3`, `~/.clap`, `~/.lv2` |

Then rescan plugins. The builds are unsigned, so Windows may ask you to confirm the first launch of the standalone app.

## Quick start

1. Insert Japan Time early in the chain, before compressors, saturators and the limiter.
2. Leave about 1.5 dB of headroom in front of it.
3. Play the loudest section. A new instance is already at its starting point, so nothing needs setting.
4. Flip **Power** to compare. The latency stays the same, so the switch is smooth.
5. For more or less of everything, click the emblem and move **Depth**.

## The faceplate

| Control | What it does |
|---|---|
| **Power** | On: processing. Off: the input passes through bit for bit, with the same latency. Output, Delta and Clock only have no effect while it is off. |
| **W/C distr.** | On: the interface follows the simulated 701, and Focus works. Off: the interface runs on its own simulated crystal and Focus does nothing. |
| **Emblem** | Click to open or close the settings. |
| **Lock** | Blinks for 1.6 seconds after a change, then stays lit. A slow pulse means the chosen word clock is not the session's rate. It never affects the audio. |
| **Up/down switch** | Click the top half to step the word clock up, the bottom half to step it down. |
| **44.1 to 192** | Show the chosen word clock. Click a lamp to choose that rate directly. |

**The word clock does not resample.** It follows the session's rate until you choose one yourself. A higher rate makes the
detectors react faster and moves the Air band up. Sessions at 352.8 and 384 kHz light the 176.4 and 192 lamps.

Drag the bottom-right corner to resize the window. Hold the pointer over a control for a short description.

## Behind the emblem

![The settings panel, opened by clicking the emblem](docs/settings-open.png)

### Sliders

Double-click a slider to return it to its default. You can also click a value and type.

| Slider | Range | Default | What it does |
|---|---|---|---|
| **Depth** | 0 to 200 % | 100 % | Scales the whole voicing, including Weight, Focus and Air. At 0 % only the inaudible clock is left. |
| **Weight** | 0 to 200 % | 100 % | The low end. Kick and bass in the centre land harder and are let go between notes. |
| **Focus** | 0 to 200 % | 100 % | The image. Firms the centre, brings side attacks forward, thins side build-up around 200 to 500 Hz and narrows the bass. Needs W/C distr. on and a stereo pair. |
| **Air** | 0 to 200 % | 100 % | The top end, which lifts on onsets and settles between them, and a small lift of low-level detail. |
| **L/R lock** | 0 to 100 % | 100 % | How much of the clock's timing error left and right share. One interface on one clock is 100 %. Inaudible at the real noise level. |
| **Noise** | 0 to 100 dB | 0 dB | Raises the clock's phase noise above its real level so you can inspect it. High settings are audible as jitter and are not realistic. |
| **Output** | -6 to +6 dB | 0 dB | Output trim. |

One part of the voicing follows Depth alone: a single detector that lifts all frequencies together on attacks.

### Readouts

| Readout | Meaning |
|---|---|
| **Added** | The average level of everything the plugin changes, in dBFS, before Output. `off` means nothing is being added. |
| **Peak** | The output's peak level in dBFS, falling back slowly. Keep it below 0 if the next stage can clip. |

### Buttons

| Button | What it does |
|---|---|
| **A**, **B** | Two complete settings. Click to switch between them. Each remembers every control, Power and the word clock included. |
| **Copy** | Copies the setting you are hearing over the other slot. |
| **Follow** | Returns the word clock to the session's rate. Lit while it is following. |
| **1.0 voice** | Uses the gentler voicing of version 1.0. Lit while it is active. |
| **Delta** | Plays only what the plugin changes. Turn it off before you bounce. |
| **Clock only** | Plays only what the clock changes. Silent at the real noise level; raise Noise to hear it. Turn it off before you bounce. |
| **Init** | Returns every control in the current slot to its default. The other slot is left alone. |

## The starting point

A new instance, the `Init` button and a double-click on any slider all return to these settings.

| Setting | Default | How well it is known |
|---|---|---|
| Noise | 0 dB, the real level | Rests on the published 701 phase noise. The parts below 100 Hz, the ripple and the interface are inferred. |
| L/R lock | 100 % | One interface on one clock has a single error for both channels. |
| W/C distr. | On | The 701 is feeding the interface. |
| Word clock | Follows the session | The clock and the session have to agree. |
| Depth, Weight, Focus, Air | 100 % each, 1.1 voicing | **Not measured.** Set from published listening reports and by-ear notes on 1.0. |

With a recording of the same passage on an interface's own clock and then on a 701, the last row could be fitted instead.

## Using it on a master and in a mix

**On a master.** Put it early, so the plugins after it work on the changed signal. At 100 % depth, peaks rose by 0.15 to
1.1 dB on the test mix, which is why headroom matters. After a simulated bus compressor, saturator and limiter, about two
thirds of the added kick and four fifths of the added side detail were left.

**On many tracks.** Start near 50 % depth, because the effect adds up. Every instance restarts its clock from the timeline
position where playback starts, so all of them run on one shared clock.

**To judge it fairly.** Match the loudness with Output, then compare with Power. On the test mix loudness stayed within about
0.12 LU, but your material may differ.

| If you want | Try |
|---|---|
| A firmer low end only | Focus and Air at 0 %, Weight at 100 % or more |
| Cleaner sides, low end untouched | Weight at 0 %, Focus at 100 % or more |
| A lighter touch | Depth at 50 %, or the 1.0 voice |
| To know exactly what changed | Delta |

These are places to start, not measured recommendations.

## Sessions, automation and formats

- **Saved sessions** keep all settings, including both A/B slots. Sessions from 1.0 open with the 1.0 voice on, so they sound
  the same. Click `1.0 voice` or `Init` to move to the current voicing.
- **Bounces repeat exactly**, because the clock always restarts from the timeline position. An instance added during playback
  joins the shared clock at the next start or jump.
- **Automation.** Every control on the faceplate and every slider can be automated, as can Delta, Clock only and the voicing.
  The A/B slots, Copy and Init cannot.
- **Latency** is 32 samples, reported to the host.
- **Sample rates** from 44.1 to 384 kHz.
- **Channels:** mono, stereo and surround up to 16 channels. In surround, matching left and right speakers are processed as
  pairs. Focus has no effect on single channels such as mono, centre and LFE.

## Troubleshooting

| Problem | Check |
|---|---|
| The plugin does not appear | Copy the whole `Japan Time.vst3` folder, not just the file inside it, then rescan. |
| The host still shows an old developer name | Rescan. Hosts often remember earlier details. |
| Nothing seems to change | Power is on, Depth is above 0 %, and Added shows a number while playing. |
| Focus does nothing | W/C distr. is on, and the track is stereo. |
| The output is thin or nearly silent | Delta or Clock only is still on. |
| Lock pulses slowly | The chosen word clock is not the session's. Click Follow. |
| Windows warns about the standalone app | The builds are unsigned. |
| The standalone app is silent | It mutes its input at first to avoid feedback. Use the Settings button in the yellow bar. |

## How it works

1. **The clock.** A rubidium oscillator's phase noise is built up from the published figures, with a small servo ripple. A
   simulated interface follows it below about 7 Hz and its own crystal above that.
2. **Re-timing.** The audio is shifted by that timing error, a tiny fraction of a sample at the real level.
3. **The voicing.** Weight, Focus, Air and the attack stage shape the result.
4. **Output.**

The code marks each part as documented, inferred or design in
[`Source/ClockEngine.h`](Source/ClockEngine.h).

## What is documented, inferred and designed

| Item | Status | Source or reason |
|---|---|---|
| Phase noise below -140 dBc/Hz at 100 Hz and -150 dBc/Hz at 10 kHz | Documented | [Abendrot](https://abendrot-audio.com/everest701/) |
| Rubidium reference, hybrid divider and PLL distribution, six word clock outputs, separate W/C switch | Documented | same page |
| About -130 dBc/Hz at 10 Hz | Inferred | the [SRS PRS10](https://www.thinksrs.com/products/prs10.html), a similar rubidium unit, publishes this |
| About -105 dBc/Hz at 1 Hz | Inferred | [a forum figure](https://www.audioaficionado.org/archive/index.php/t-27643.html) for the PRS10 |
| Servo ripple at 70 Hz and 140 Hz | Inferred | see "Which rubidium?" |
| The interface follows the 701 below about 7 Hz and its own crystal above | Inferred | fits [RME's figures](https://www.archiv.rme-audio.de/old/english/techinfo/steadyclock.htm) for its own loop; the parts of the Hapi III manual I could read give none |
| The interface crystal's phase noise | Inferred | typical of a good audio crystal |
| Weight: kick and bass emphasis, low-frequency phase restoration | Design | the brief for this plugin, and reports of clearer lows |
| Focus: six-band centre focus, direct side attacks, less side mud, narrower bass | Design | the brief for this plugin, and reports of localisation |
| One detector lifting all frequencies together on attacks | Design | "high/low sounds with attack ... aligned with each other" ([S6L interview](https://abendrot-audio.com/learn/701avid/)) |
| Air: an air band that settles between onsets, and a lift of low-level detail | Design | "haziness" disappearing (same interview), "subtlest musical nuances" ([Komatsu interview](https://abendrot-audio.com/learn/KMD/)) |
| What the rate selector does to the sound | Design | a plugin has no word clock output to switch |

## Which rubidium?

A rubidium servo wobbles its own frequency slightly to stay on the atomic line, and the rate identifies the module:

| Rate | Module |
|---|---|
| 70 Hz | [SRS PRS10](https://www.thinksrs.com/downloads/pdfs/manuals/PRS10m.pdf) |
| 127 Hz | Efratom FRK ([forum](https://www.eevblog.com/forum/metrology/few-questions-on-rubidium-standards-operation/)) |
| 137 Hz | HP 5065A, a rubidium standard (same forum) |
| 152 Hz | [Efratom LPRO](http://www.ham-radio.com/sbms/LPRO-101.pdf) |
| 156 Hz | [Microsemi SA.22c](https://www.rdrelectronics.com/skip/feb/SA22c.pdf) |
| 417 Hz | FEI FE-5680A (same forum) |

The LPRO's 152 Hz was considered first, but that module is a poor match for the 701. It is
[specified](https://xdevs.com/doc/SpectraTime/lpro_spec.pdf) no better than -130 dBc/Hz at 100 Hz, while the 701 claims below
-140. Of these modules, the PRS10 is the only one I found publishing both of the 701's figures: below -140 dBc/Hz at 100 Hz and
±5×10⁻¹¹ at shipment. Its ripple is at 70 Hz with a second harmonic at 140 Hz. Abendrot names no module, so this stays an
inference. Opening a 701, or a spectrum of its 10 MHz output, would settle it.

At a real 701's level none of these rates is audible.

## The evidence for hearing any of this

The interviews are on Abendrot's own site, so treat them as testimonials. Independent evidence points the other way:
[Sound on Sound](https://www.soundonsound.com/techniques/does-your-studio-need-digital-master-clock) measured external
clocks making converters equal or slightly worse, and
[Ashihara et al.](https://www.jstage.jst.go.jp/article/ast/26/1/26_1_50/_article/-char/en) found listeners needed several
hundred nanoseconds of random jitter to hear it in music. The voicing was never compared with a real 701.

## Version history

- **1.1.2** The developer name is wavRely. The sound is unchanged.
- **1.1.1** Added Init, which returns every control to the starting point. The sound is unchanged.
- **1.1.0** See below.
- **1.0.0** First version.

### New in 1.1

- **New voicing.** More solid low end, cleaner and more direct sides, a firmer centre. On the synthetic test mix, kick
  peaks in the centre rise by about 1.4 dB (0.4 dB in 1.0), and the 1.3 dB of side energy that 1.0 added at 180 to 450 Hz is gone.
- **Weight, Focus and Air** set the low end, the image and the top separately, under Depth.
- **A/B slots**, a readout of what is being added, and a `Clock only` button to hear the clock's part alone.
- **A fuller clock model:** the rubidium servo ripple, and an interface that follows the 701 through its own loop.
- **One shared clock.** Every instance restarts its clock from the timeline position where playback starts, so all of them
  run together and bounces repeat exactly. An instance added during playback joins at the next start.
- **Sessions saved with 1.0 keep the 1.0 sound.** Press the `1.0 voice` button to leave it, or to compare.
