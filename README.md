# Touch Ping

**Percussive filter bank** for the Synthux Touch 2 (Daisy Seed)
By Hudson Kwantes

A filter bank designed for experimental percussion, polymetric rhythms and spectral processing. Seven resonant filter voices are pinged by an internal sequencer, by the voice pads, or gated against external audio.

---

## 1. Sound Parameters

| Control | Name | Function |
|---|---|---|
| **S30** | FREQ | Adjusts the frequency distribution of the seven resonant voices. |
| **S31** | MIX | Mixes internal filter pings (INT, CW) and external spectral gating (EXT, CCW). With no external audio connected, MIX attenuates the internal volume. |
| **S32** | PING DECAY | Decay length of all resonant filter pings. CCW short plucks, CW long sustains. |
| **S36** | CHARACTER | Distribution of modulation effects across the filters. Sweep through thumps, noise and glitches. |

## 2. Sequencing & Rhythm

| Control | Name | Function |
|---|---|---|
| **S33** | TRIG REPEAT | Number of trigger repetitions within the set delay time. Range 1 to 8. |
| **S34** | TRIG DELAY | Global delay time for trigger repetitions. Fully CCW the delay is off. Quantized to tempo: 1/32, 1/16, 1/8, 1/4. |
| **S35** | LENGTH | Global step length of all 7 sequencers. Range 1 to 16 steps. |
| **S37** | TILT | Distribution of step lengths across the voices' sequencers, for instant polymetric rhythms. |

## 3. Performance

| Control | Name | Function |
|---|---|---|
| **S09 / S10** | TRANSPORT | Down = STOP, Mid = PLAY, Up = RECORD (non-destructive overdubbing). |
| **S07 / S08** | PERFORMANCE MODE | Down = hold pads to mute voices during play. Mid = no effect. Up = hold pads to unmute voices during play. |
| **P03 – P09** | FILTER VOICES | Touch pads for the 7 filter voices. Pads play in STOP, in PLAY (performance mode Mid), and record in RECORD. |
| **P00** | CLEAR | Hold, then touch a voice pad to erase its programmed rhythm. |
| **P01** | RESET | Hold for 2 seconds to reset the instrument. |
| **P02** | SHIFT | TBD. Feedback is welcome on how a shift function could help. |
| **P10** | CLICK | Toggles the click track to aid recording. |
| **P11** | TAP TEMPO | Sets the tempo, indicated by the LED. Range 40 to 240 BPM. |

---

## 4. Directory Structure

```
SpectralDrumV2/
├── Makefile                      # Top-level build file (delegates to touchping/)
├── README.md
├── LICENSE
├── assets/
│   └── touch.jpeg                # Hardware PCB diagram
├── touchping/                    # Touch Ping firmware
│   ├── Makefile
│   ├── main.cpp                  # Audio callback, controls, transport, pads
│   ├── ResonatorBank.h           # The 7 resonant filter voices
│   ├── FrequencyDistribution.h   # S30 frequency presets
│   ├── Character.h               # S36 modulation distribution
│   ├── Crush.h                   # Bit and sample-rate reduction
│   ├── DecayDistribution.h       # Per-step decay variation
│   ├── Sequencer.h               # 7 polymetric step sequencers
│   ├── TriggerDelay.h            # S33/S34 trigger repeats
│   └── Transport.h               # Stop / play / record states
├── touch/                        # Synthux Touch hardware drivers
│   ├── touch.h                   # Single-include header
│   ├── pads.h / pads.cpp         # MPR121 12-pad capacitive driver
│   ├── knobs.h / knobs.cpp       # 8-channel analog input wrapper
│   ├── switches.h / switches.cpp # Dual 3-position toggle switches
│   ├── mvalue.h                  # Soft takeover utility
│   ├── latch.h                   # Latch manager
│   └── log.h                     # Serial debug logger
└── lib/                          # Submodules (libDaisy & DaisySP)
```

To build and flash (hold BOOT, press RESET, release BOOT to enter DFU mode first):

```bash
make -j4
make program-dfu
```

---

## 5. License

MIT
