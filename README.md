# VELVET — Castle Audio
## Altec 436C-inspired vari-mu tube compressor | v0.2.0

A new stereo/mono VST3 audio effect for macOS. New center-meter, dark-green 436C-inspired photographic-style artwork, four working knobs with typed values, live gain-reduction meter, nine factory presets, 4x oversampling, stereo linking and line-amplifier operation.

This is a schematic-informed, specification-calibrated **behavioral emulation**, not an authorized Altec product, a component-level SPICE simulation, or a measurement-trained model of a physical serial number. The stock 436C remains available unchanged; two additional independently selectable processing profiles are inspired by the Abbey Road/EMI RS124 modifications. These are engineering approximations, not measured RS124 replicas or an Abbey Road-authorized product.

## 1. Build on GitHub (same process as the Castle Audio plugins)

1. Extract the ZIP. Use your existing private GitHub repository `VELVET` (or create one if this is your first build). Replace the old root-level source files with the files in this archive.
2. Upload all extracted source files at the root of the repository (not inside an additional folder).
3. Open **Actions** → **New workflow** → **set up a workflow yourself**.
4. Name the workflow `build-velvet.yml`. Copy the entire contents of the supplied root-level `build-velvet.yml` file into the editor. Commit.
5. Select **Build VELVET** → **Run workflow**. The workflow tests the DSP, fetches JUCE 8.0.8, builds the VST3 for arm64 and x86_64 on macOS, ad-hoc signs it, verifies both architectures, and packages it.
6. When the run turns green, download the **VELVET-Universal** artifact. Extract the artifact and open the `VELVET-Universal.pkg` installer.
7. The installer targets `/Library/Audio/Plug-Ins/VST3/VELVET.vst3`. Restart/rescan the DAW. If the DAW is running under Rosetta, the x86_64 slice is present; if it is native Apple Silicon, the arm64 slice is present.

The supplied ZIP is **source code and a build pipeline**, not a precompiled installer. The native build has not yet been executed here. The package is ad-hoc signed, not Developer ID signed/notarized; your macOS security settings or host may require user approval. On a Mac with Xcode command line tools, CMake >= 3.24, and network access to GitHub, you can also run `bash 'Build Installer.command'` in the extracted folder.

No standalone, AU, AAX or Windows format is built.

## 2. Controls

| Control | Function |
|---|---|
| INPUT | -36 to +36 dB relative to digital unity. Drive the tube/control stage; more input yields more gain reduction in COMP mode. |
| THRESHOLD | Virtual 0 to +16 dBm output onset; also raises the compression ratio from 2:1 to 4:1. The actual ratio appears beneath the knob. Lower settings start compressing earlier but more gently. |
| RELEASE | .30–1.30 seconds, the nominal 63% control recovery time, as on the original. Attack is fixed per circuit profile: 50 ms stock, 18 ms Abbey Studio, 54 ms Abbey Cutter. The three attack values are nominal control time constants; 18/54 ms are modeled choices. No modern attack knob is added. |
| OUTPUT | -24 to +24 dB after the modeled circuit and detector. Match levels or compensate before the next plugin; does not drive the detector. |
| COMP / LINE AMP | COMP applies variable-mu-style gain control. LINE AMP removes compression while keeping the tube/transformer color and bandwidth, analogous to operating the hardware without its 6AL5 control tube. It is not a hard bypass. |
| LINKED / DUAL MONO | Linked stereo uses the larger of the two detected powers, applying equal reduction to both channels. Dual mono controls each independently. This is a digital extension of the mono hardware. |
| METER | Actual gain reduction in dB, not output loudness. Shows the larger channel reduction in dual mono. |

Click the value area under each knob to type an exact value; double-click the rotary control to return to its default. Drag vertically or horizontally to turn the knob. Presets update the ordinary DAW-automatable parameters, including Circuit Profile. "Studio / Custom", "Cutter / Custom", or "436C / Custom" identifies the active circuit even if you change the knob settings. Existing v0.1 sessions default to 436C when restored.

### Reference level

A virtual +4 dBm signal is mapped to -18 dBFS **RMS**. This implies threshold 0 dBm = -22 dBFS RMS and +16 dBm = -6 dBFS RMS. This is a digital calibration choice, not a physical voltage or impedance conversion. A sine's peak is 3.01 dB above its RMS value. The original maximum-rated +24 dBm is a virtual +2 dBFS RMS, above host unity: therefore the internal path has floating-point headroom and the output trim is important. There is deliberately no hard digital limiter; use OUTPUT to avoid clipping downstream. Absolute microphone/line insertion gain and actual load impedances are not imposed on DAW playback.

### Starting points

- **Original 436C:** balanced initial values; turn up INPUT until you see roughly 2–5 dB reduction.
- **Abbey / Studio:** 6 dB INPUT, 2 dBm threshold (2.25:1), 0.30 s RELEASE, 3 dB OUTPUT. Faster tracking dynamics and a tighter modeled tube balance.
- **Abbey / Cutter:** 2 dB INPUT, 3 dBm threshold (2.375:1), 0.90 s RELEASE, 2 dB OUTPUT. Relaxed transients and gentle program leveling.
- **Felt Piano:** softer threshold, longer release to preserve expressive decays.
- **Film Strings:** lowest threshold, longest recovery, gentle leveling of sustained phrases.
- **Vocal Leveler:** moderately driven, slower, rounded phrasing.
- **Bass Weight:** more drive, quicker release for distinct notes.
- **Mix Glue:** subtler drive and release for program averaging.
- **Tube Line Amp:** compression disabled, drive and output trimmed in opposite directions.

These are original suggestions, not presets taken from vintage hardware, a particular production, or another plugin. Source material and gain staging determine the result. Compare using DAW bypass at matched listening volume.

## 3. Original equipment research

Primary source: **Altec Lansing 436C Compressor Amplifier — brochure, operating instructions, parts list and schematic 8192-1** (1966 brochure; operating instructions included in the scan).
- Full six-page PDF: https://aboutprosound.com/wp-content/uploads/2022/10/Altec-436C.pdf
- Technical specifications: https://aboutprosound.com/wp-content/uploads/2022/10/Altec-436C.pdf#page=3
- Operating controls and transfer graph: https://aboutprosound.com/wp-content/uploads/2022/10/Altec-436C.pdf#page=4
- Parts list: https://aboutprosound.com/wp-content/uploads/2022/10/Altec-436C.pdf#page=5
- Full circuit schematic: https://aboutprosound.com/wp-content/uploads/2022/10/Altec-436C.pdf#page=6
- Alternate scan: https://funkwerkes.com/web/wp-content/techdocs/Altec_Lansing/Altec-436C-CompAmp.pdf

### Signal path and documented numbers

The bridging input transformer (T1, Altec 4651A) feeds a push-pull gain-control circuit using a 6BC8 dual triode. The 6CG7 output stage drives the balanced T2 (Altec 16402). The 6AL5 detector controls the gain cell; removing this detector tube converts the machine into a line amplifier. T3 is the 6216 power transformer. The circuit uses a paired volume control, matched 47 kΩ resistors, 1 MΩ grid resistors and 34 Ω meter-related resistor. P2 is the 1 MΩ release potentiometer; P3 is the 25 kΩ threshold adjustment. The 270 kΩ resistors and control-capacitor network are consistent with the approximately 0.3–1.3 s recovery range. The service schematic, not guesswork about the hardware's appearance, informs the DSP structure.

| Original manufacturer's specification | VELVET implementation |
|---|---|
| 6BC8 / 6CG7 / 6AL5 valve complement | Gain-dependent push-pull soft curvature; small asymmetry; rounded output-stage transfer; envelope detector. |
| 50 ms attack | 50 ms control-envelope time constant (63.2% rise convention); separate 4 ms RMS detector. |
| 0.3–1.3 s release, 63% recovery | Exact discrete-time one-pole recovery at the selected setting. |
| 0 to +16 dBm threshold | Same virtual units, mapped to -22 to -6 dBFS RMS. |
| 2:1 to 4:1 coupled ratio | Endpoints exact; linear interpolation of ratio between them is an engineering choice, with a 3 dB soft knee. |
| 30 dB maximum reduction; 22 dB at highest threshold before distortion | 30-to-22 dB interpolated control limit. |
| ±1.5 dB, 30 Hz–15 kHz | Filter poles at 12 Hz and 26 kHz plus 3 Hz DC rejection; tested at selected frequencies. |
| +24 dBm rated straight amplifier output | Floating-point internal headroom; progressively rounded overload beyond the nominal rated level, not a calibrated physical rail. |
| THD below 1.5% at 25 dB GR (35 Hz–15 kHz) and below 2.5% at 30 dB GR (25 Hz–10 kHz), lowest threshold | Tuned nonlinear transfer; tests at discrete frequencies in these ranges. Not certification across every operating condition. |
| Gain 56 dB from 15 kΩ; 40 dB bridging 600 Ω (brochure engineer spec separately says 42 dB) | Digital unity-referenced input trim. No fixed 40/56 dB boost, physical impedance or mic preamp model. |
| Noise 74 dB below rated output, equivalent input noise -111 dBm | No added hiss or mains hum by design; retain quiet digital signal floor. |
| 15 kΩ balanced bridging input; 150/600 Ω load, mono | Stereo/mono processing; transformer LF coloration approximate, no physical impedance model. |
| Dark green, 19 x 3.5 x 6 inches, 8.5 lb | Distinct original dark green photographic panel, inspired by this era, not a reproduction of someone else's software interface. |

One brochure specification line appears to give a negative upper threshold, but the official operating section, the ratio statement, and the engineering requirements all specify **positive +16 dBm**. The operating manual's THD lower frequency for 30 dB is 25 Hz; one brochure paragraph gives 35 Hz. The tests include 25 Hz. The transfer graph was not digitized; intermediate values are modeled from documented endpoints.

Additional valve reference: https://frank.pocnet.net/sheets/049/6/6BC8.pdf (6BC8 characteristics; not a measured model of an individual tube).

### Historical and listening reference material

**Be precise about the Abbey Road connection:** Abbey Road's own history identifies the RS124 as a substantial redesign of the Altec **436B**, not an original 436C. Modified units varied in attack and release between serial numbers. It links their sound to the Beatles, the Shadows and the Zombies, and describes applications including bass, guitar and rhythm-bus compression. Those recordings are contextual inspiration, not clean stock-436C input/output measurements.

- Abbey Road studio history: https://www.abbeyroad.com/news/rs124-compressor-gearthatmadeus-3174?search=Altec+436B
- Detailed Abbey Road history: https://www.abbeyroad.com/news/the-history-of-the-rs124-compressor-from-creation-rediscovery-plugin-2873
- Electrical Audio's *modified* 436C: https://www.electricalaudio.com/outboard-1/p/altec-436c — useful evidence of slow, restrained bass and vocal leveling.
- World Pro Audio 436C modifications: https://www.worldproaudio.com/Pro-Audio-Equipment-Modification/WPA-Altec-436C-mod — explains why modern studio units often add an output attenuator and accessible knob shafts.
- **436C hardware audio example:** JML Studios, https://www.youtube.com/watch?v=40R8vAPVNJc — reported processed stems from 0:14, transformer discussion from 8:11 and stereo unlinking from 15:24. This is a studio hardware example; its individual unit's modifications and gain staging prevent exact stock-model calibration.
- Modern 436-family descendant listening example: B&H Pro Audio, https://www.youtube.com/watch?v=WiWwqlZnMIg — P.LANE Type 436 hardware audio examples at 11:15 and full mix at 12:09; not an original Altec unit.
- Another 436C processed-audio discussion: https://gearspace.com/threads/retro-sta-level-cl1b-mc77-distressor-el8-processed-files.482178/page-8

These external links were located as listening references, not auditioned, downloaded, re-recorded or analyzed into a model. No claim is made that any specific released recording used a stock 436C. Use controlled re-amping of unprocessed stems through a real 436C to refine a future measured model.

## 4. DSP design, not just a generic preset

The original threshold refers to output level, so at steady state the above-knee feedback law can be expressed as GR = (R-1)(Lout-T) and Lout = Lin-GR. VELVET solves the equation directly: GR=(1-1/R)(Lin-T). This retains the static ratio while avoiding a numerically unstable sample-by-sample feedback loop. A smooth 3 dB knee transitions from unity to compression. A short power detector drives separate attack and release smoothing. This is output-referenced **behavior**, implemented as a feed-forward mathematical equivalent for the static curve, not a literal simulation of the 6AL5 circuit.

Gain reduction drives curvature in a symmetric rational soft-transfer function, with a smaller asymmetric term representing mismatched push-pull branches. A simple low-frequency flux state introduces frequency-dependent rounding. The output stage rounds progressively at high internal levels. The original 6CG7 stage and transformers are represented by these approximations rather than a multi-node electrical solver. The harmonic coefficients are fitted against published THD limits, not extracted from physical valve curves. Four-times oversampling in the native wrapper mitigates foldback from nonlinear processes and reports the integer oversampler latency to the host. Both modes smooth automation; all audio code works without per-block allocation after prepare, including splitting oversized host blocks.

The visual meter is driven from the true calculated reduction, with a short display damping. The revised original-hardware-inspired panel uses a centered cream meter, large separate Bakelite input/output knobs, smaller release/threshold controls and functional up/down toggles. Background artwork and the separate high-resolution knob texture are embedded at compile time. The preview is a layout render of the same imagery and control positions, not a screenshot of a running DAW.

## 4a. New Abbey / Studio and Abbey / Cutter circuit profiles

Abbey Road's archive describes the 1959 RS124 as a substantial redesign of the Altec 436B, and distinguishes fast 60070B tracking units from the slower cutting-room units. The contemporary licensed hardware reproduction review reports a roughly threefold attack/recovery speed difference for the faster unit. Historical units varied; no authenticated measurements of serial-specific time constants or transformer transfer functions were available here.

- Abbey Road official profile history: https://www.abbeyroad.com/news/introducing-our-latest-collaboration-with-waves-audio-abbey-road-rs124-2871
- Original studio context: https://www.abbeyroad.com/news/rs124-compressor-gearthatmadeus-3174
- Licensed hardware reproduction review and serial-number differences: https://www.soundonsound.com/reviews/chandler-rs124
- Hardware recreation review with comparative guitar and drum-bus examples: https://www.amazona.de/test-chandler-limited-rs124-kompressor/
- Historic plugin guide mirror explaining varying timing and manual HOLD: https://manualzz.com/doc/7204990/abbeyroad-rs124-60050a--61010b--60070b-compressor-user%E2%80%99s-...
- Circuit reconstruction discussion (secondary, not an authenticated EMI service document): https://groupdiy.com/threads/altec-436a-recovery-time-selection-switch.75582/

VELVET's added Circuit Profile parameter selects actual DSP behavior. Stock keeps its original feed-forward solution of the static output-referenced curve and 50 ms control timing. Abbey/Studio and Abbey/Cutter blend in a virtual output-referenced feedback error controller: the detector's estimated RMS level after the current gain reduction drives the next control update. Rate compensation accounts for the closed-loop slope. The two modified profiles use estimated 18 ms and 54 ms attack time constants; default release settings are 0.30 s and 0.90 s. They also reduce modeled push-pull asymmetry and odd curvature to represent the more balanced, feedback-influenced circuit. These coefficients and exact times are engineering choices, not recovered physical measurements. The mode weights transition over 50 ms for click-free switching and are stored in the project state.

To keep the four-control layout and preserve existing automation, the stock 0.30–1.30 s user-adjustable release range and the stock coupled threshold/ratio knob are retained across profiles. Unlike the historic EMI modifications this implementation has no six-position long recovery selector, manual HOLD, exact physical balance trimmers or measured 200-ohm transformer loading. It does not imitate the later commercial SuperFuse plugin feature. This is a separate RS124-inspired sound, not a claim of exact circuit recreation.

Tests at 192 kHz, equal input and threshold: with a 10 dB steady reduction target, the stock profile reaches 3.09 dB after 20 ms, Studio 6.39 dB and Cutter 2.90 dB. After a further 300 ms of silence, Studio with its preset release retains 3.78 dB, versus 7.25 dB for Cutter. The modified feedback profiles also pass the low/high threshold static ratio checks. The native VST3 has yet to be compiled or auditioned in a macOS DAW.

## 5. Verification

`TestDSP.cpp` is a dependency-free C++17 test of the actual DSP core (also run by GitHub Actions). It verifies the 2:1–4:1 static slope in all circuit profiles, distinct Studio/Cutter attack and release behavior, compression ceilings, envelope attack/release time constants, sampled line-amplifier frequency response, discrete-frequency distortion around 25 and 30 dB of GR, stereo link / dual mono, and finite outputs under continuously varied settings at several rates. See `TestResults.txt` for the actual measurements from a local 192 kHz core run. The native wrapper and oversampler have not yet been compiled or run inside macOS/JUCE; DAW validation is outstanding.

`RenderDemo.cpp` synthesizes a short original piano-like phrase and processes it through the same core at 192 kHz. It creates a 48 kHz stereo WAV in two sections, 0–7 seconds dry, 7–8 seconds silence, 8–15 seconds processed. Both sections are RMS matched. The render uses simple averaging to decimate, not the plugin's JUCE oversampling filters, so is an illustrative core demo rather than a DAW bounce. The optional RenderModelDemo.cpp compares the three profiles on the same synthesized source, with matched RMS playback level.

For a real-unit comparison, record matched dry and re-amped 436C signals: stepped 1 kHz levels, burst envelopes, sine sweeps, two-tone IMD, low-frequency heavy transients, vocals and sustained strings. Measure the knee, threshold vs ratio, GR-dependent spectra, attack/release at several levels, noise/transformer response and the unit's output headroom. These measurements would allow further calibration and should precede claims of exact hardware emulation.
