# Historical notes — not current operating instructions

The current GPLv3 release is version 1.24, based on 1.16.9. The historical versions below are retained solely for development reference. Use the current root README instead.

# Radio Two 1.12 — Subtle corner marks
Developed by TuringMindset — private hardware-test milestone.
Official SDK 1.5.1/API 88.2, target 7.

## Important first-launch recommendation
**Open Radio Two for the first time in a non-urgent situation.** The default
11.5-second introduction and splash screen may be inconvenient when time
matters. Familiarize yourself with the app and enable Quick start under
Radio settings to bypass both startup screens before you need rapid access.
Radio Two is not an official emergency service.

## What's new in 1.12
- Three original monochrome 7×7-pixel corner marks: an upside-down pineapple
  in Radio settings (radio selection/configuration), a key in FM control
  (transmitter), and a lock in the Receiver menu and live/scan receiver views.
  All are positioned at the lower left; nearby text is inset as needed.
- Marks are decorative only and do not indicate encryption, authentication,
  a security state, or RF transmission status. Existing controls, receiver
  audio, RF drivers, startup settings and MIDI sequences are unchanged.
- The marks use 21 bytes of read-only bitmap data, with no new timers or
  framebuffers. Two small SDK view stacks overlay the standard menus.

## From 1.11
- The intro hand now lifts first, then unfolds and separates its fingers
  before withdrawing. Four independently articulated finger silhouettes,
  staggered lengths, curved fingertips, nail and joint details; thumb
  rotates upward from its root. Fixed the small placement-height discontinuity
  from 1.10. Portions of the hand are naturally cropped by the edge of the
  128×64 display. The original radio, reference-refined Flipper casing,
  11.5-second timing, and Press OK to skip footer are retained.
- About uses a persistent title showing Radio Two 1.12 and a scrollable body.
  Developed by TuringMindset, supported external hardware and acknowledgments
  appear in that order. Use Up/Down to scroll and Back to return.
- Special thanks to friends and the developers of the Flipper Zero.
- Original intro and meter melody data, nominal -3 dB intro gain, Quick start,
  radio and receiver drivers, and settings are unchanged.

## Design philosophy
Radio Two was designed with inexpensive, connected external hardware in mind.
The goal is to extend the Flipper Zero's radio capabilities with affordable,
compatible add-on modules rather than requiring expensive specialized equipment.
External hardware is optional for the built-in CC1101 functions.

## Supported external hardware profiles
These are implemented software profiles, not a claim of universal module
compatibility. Check the exact board pinout and documentation first.
- CJMCU-4713 (SI4713): FM transmission and receive-level measurements.
- Compatible external CC1101: Sub-GHz TX/RX.
- PINGEQUA RF Lab Extra-7 board layout: CC1101 + NRF24L01+, including
  receive-only 2.4 GHz features. Physical interoperability pending.
- Optional SI4703 tuner: FM audio on the module's audio output. Experimental.
- Built-in CC1101 also supported; external hardware is not required for
  internal radio functions.

## Build and validation
Clean SDK build and APPCHK, and all 12 host test suites passed, including
corner bounds, transparent XOR rendering, menu input pass-through and
cleanup. All 102 animation frames decode; the packaged frame asset was
verified byte for byte. FAP size 161,644 bytes (+1,796 bytes), frame asset
76,800 bytes. App and Receiver each add a 12-byte view-stack handle to their
main structs; SDK view allocation overhead is additional. No new tasks,
framebuffers or radio buffers. Physical display readability and hardware
testing remain pending.

---

## Historical 1.10 reference
The 1.11 credits and hand motion plus the 1.12 changes above supersede the
introductory details below. Startup options and receiver/radio features
remain applicable.

# Radio Two 1.10 — Reference-refined intro and Quick start
Private hardware-test milestone — official SDK 1.5.1/API 88.2, target 7.

## Important first-launch recommendation
**Open Radio Two for the first time in a non-urgent situation.** The default
11.5-second introduction and splash screen could be inconvenient when time
matters. Familiarize yourself with the controls, then enable Quick start
before you might need rapid access to the app. Radio Two is not an official
emergency service and should not be relied upon as a substitute for established
emergency communication procedures.

## Startup controls
From the dashboard press OK for the main menu, then open Radio settings.
- **Quick start: ON/OFF** (default OFF, first entry in Radio settings).
  ON opens the operational dashboard directly at launch. Both the animated
  intro and the static splash are bypassed, and no intro audio or animation
  timer is started. Turning it OFF restores your saved intro/music preferences.
- **Startup intro: ON/OFF** (default ON) controls the animation only when
  Quick start is OFF. OFF retains the static splash.
- **Intro music: ON/OFF** (default ON) independently controls intro music.
- **Replay intro** manually plays the intro even when Quick start is ON.
  This is refused during an active radio/audio session.
- While the animation is running the fixed footer says **Press OK to skip**.
  Press OK (or any short/long button press) to stop playback and go directly
  to the dashboard; no second press through the splash is necessary.
  A normally completed intro still reaches the familiar static splash.
- All three switches are saved in apps_data/radio_two/intro.txt. Existing
  two-character 1.9 records are accepted without losing preferences; the
  new Quick start flag defaults OFF. If SD writing fails, the switch changes
  for this session only. The previous radio settings.bin format is untouched.

## Refined artwork
Original 128×64 monochrome vector art redrawn from your reference photos:
the device has its angular nose and bevel, wider casing, correctly located
LCD, circular D-pad with center/select and four arrows, separate Back button,
FLIPPER wordmark and microSD slot. The hand is redrawn with a smooth palm,
tapered wrist, rounded thumb and fingers, nails, curved joint creases, and
a slightly articulated release. The same vintage radio background remains.
The camera zooms into the 1.8-style splash, with the new 1.10 label.
102 frames, 11.5 seconds; fixed native one-bit skip footer while animated.
Source includes the original generator; reference photos are not embedded.

## Audio
The same 1.9 intro note sequence and fade are retained. Only the introductory
speaker volume is multiplied by 10^(-3/20)=0.7079458: maximum HAL volume
0.60 becomes approximately 0.42477. This is a nominal -3 dB amplitude change,
not a measured sound-pressure level; actual loudness depends on the Flipper
speaker, firmware and physical conditions. The original meter melody, its
volume setting, receiver audio and transmission settings remain unchanged.

## Optimization and testing
Packed frame data 76,357 B stored in the FAP file-asset section on SD, streamed
one frame at a time. Main App struct 3,684 B (+4 B vs 1.9), temporary intro
controller 1,072 B, model 1,032 B; SDK overhead additional. No new worker
thread; Quick start skips allocating the intro controller, view and timer.
Compiled FAP 159,096 bytes. All 11 host suites pass; introduction test
also passes AddressSanitizer and UndefinedBehaviorSanitizer (leak checking
disabled). Clean official SDK build and APPCHK passed. Physical device
testing and actual acoustic dB measurement remain pending.

---

## Historical 1.9 reference
The current startup settings, one-press skip, visual art, memory sizes
and intro volume above supersede the older introductory details below.
The original receiver and radio reference remains applicable.

# Radio Two 1.9 — Animated startup intro
Private hardware-test milestone — SDK 1.5.1/API 88.2, target 7.

## Startup
- On launch, a native 128×64 monochrome animation shows a vintage portable
  radio, a slender hand placing a Flipper on the table, the hand withdrawing,
  a gradual camera pan and a rapid zoom into the device's screen.
- At 10.8 seconds the actual 1.8-style home renderer takes over (version
  label updated to 1.9); playback ends at 11.5 seconds. Press any button
  briefly (or long-press) to skip directly to the normal splash.
- In Main menu > Radio settings: Startup intro ON/OFF, Intro music ON/OFF,
  and Replay intro. The two switches persist in apps_data/radio_two/intro.txt;
  both are ON by default. Replay works even if startup intro is disabled.
  Settings are separate from legacy settings.bin and do not affect the radios.
  If the SD card cannot save a setting, it applies for this session only.
- The intro cannot start while a radio session, FM transmission or audio
  playback is active. Contended speaker means silent animation, not a wait.
  If the bundled asset is missing, invalid or becomes unreadable, the intro
  is skipped or stopped safely. Nothing is transmitted during the intro.

## Music
Original MusicForApp Introduction.MID is supplied in the source archive,
  untouched (455 notes, default MIDI 120 BPM, 18 seconds).
To meet the requested 7–12 second length, use the opening 11.5 seconds at
the original tempo, rather than speeding up the arrangement. The Flipper's
single-tone buzzer plays overlapping voices as rapid arpeggios (473 timed
speaker events). Short overlapping segments are reduced as necessary and
notes below A2 are octave-folded upward to help bass pitch classes remain
audible. The output is not polyphonic instrument playback. The music fades
from 10.6 to 11.5 seconds; no additional sound after the intro.
The original 1.8 Sub-GHz meter melody is unchanged, and remains muted by
default. The intro's music switch is independent of receiver sound.

## Memory and assets
102 independent monochrome frames are compressed and bundled in the FAP's
non-allocated .fapassets section; the SDK packages them as a file asset
available via APP_ASSETS_PATH("intro.rta"). The app reads only the current
frame from SD. The animation data is 67,279 bytes. The playback controller
(1,072 B) and locking display model (1,032 B) are allocated only during the
intro and freed on completion or skip, plus SDK view/timer/file overhead.
The code and audio/frame index tables add 5,428 B in .text/.rodata versus
1.8; the main App struct grows by 4 B. No worker thread, no RF driver
changes, and no additional ongoing animation buffer after the intro.

The original MIDI and reproducible generators are in the source archive:
    python tools/embed_intro_midi.py
    python tools/make_intro_art.py
The latter requires Python Pillow and DejaVu Sans Condensed Bold font.
Run from archive root. Assets already generated; these tools are NOT needed
to compile with ufbt. The included GIF is a silent preview of animation
frames; the firmware additionally uses the existing splash renderer.

## Validation
Clean official build, APPCHK, all eleven host suites, ASan/UBSan on new
intro lifecycle tests (leak checking unavailable in sandbox), byte-for-byte
verification of packaged frame asset and input MIDI files. Actual device
timing, speaker timbre/fade, and SDK asset extraction need physical testing.

---

## Historical 1.8 reference
The original meter melody, receiver behavior and all RF functionality below
remain applicable; startup behavior is superseded by the 1.9 section.

# Radio Two 1.8 — User-composed Sub-GHz meter melody
Private hardware-test milestone for official SDK 1.5.1, API 88.2, target 7.

## Sub-GHz signal meter
- Open Receiver > Sub-GHz signal meter. Sound is OFF by default (MUTE).
- Press Down to enable the built-in melody (LOOP). It repeats continuously
  regardless of measured RSSI, until Down is pressed again or the meter is
  exited with Back. BUSY indicates the speaker is unavailable; the meter
  continues sampling and retries acquiring the speaker.
- Left/Right tunes the frequency and Up switches bands without interrupting
  the active melody. OK opens frequency presets. Fresh meter entry is silent.
- Receiver audio settings > Tone volume controls the melody's speaker volume.
  The Sub-GHz scan gate continues to affect scan tones, not the meter melody.
- Other receiver sounds, raw audio mirror, FM transmit and receive functions
  are unchanged. No external module or SD-card melody file is required.

## Original MIDI
The supplied MusicForApp.MID is preserved in ../assets; its 64 monophonic
note pitches, 125 ms start spacing, and final rest are embedded as flash data.
The file has no tempo event, so the standard MIDI default of 120 BPM is used.
Each original 59.615 ms note is rounded to a 60 ms speaker gate; the remaining
65 ms is silent, for an 8-second nominal loop. The Flipper buzzer plays
single pitches, not the MIDI instrument timbre. A one-shot event-loop timer
schedules against the loop clock to avoid cumulative drift; actual timing
may be delayed briefly by other dispatcher work. No added worker thread,
audio buffer, SD-card reads or writes. The original MIDI is included for
future edits, and tools/embed_midi.py regenerates the C table:
 
    python tools/embed_midi.py assets/MusicForApp.MID radio_two/rt_meter_melody.c

Run from the source archive root. This converter is deliberately limited to
the regular monophonic sequence format used by this melody.

## Validation
Clean official SDK build and APPCHK; ten host suites pass, including two
complete loops, note sequence, muting, tuning, contention, delayed timer
callbacks, rollover and cleanup. The receiver UI test also passes AddressSanitizer
and UndefinedBehaviorSanitizer (leak checking off). FAP 73,372 bytes;
App 3,676 B, receiver controller 372 B (+12), display model 152 B, stack
4,096 B; small SDK timer object allocated lazily. Physical testing pending.

---

## Historical 1.7 reference
The 1.8 Sub-GHz signal meter behavior above supersedes the older audio
settings and signal-meter instructions below.

# Radio Two 1.7 — Internal and SI4713 receiver refinement
Private hardware-test milestone for official SDK 1.5.1, target 7 / API 88.2.

## Focus
Use the built-in CC1101 and the user's CJMCU-4713 / SI4713 FM module first.
The receiver menu now lists the raw Sub-GHz listener, SI4713 FM measurement
and sweep, and Sub-GHz meter/scan first. External CC1101, optional SI4703,
and PINGEQUA dual-radio options are retained below the primary workflows.
No PINGEQUA board is required. Power off before changing external hardware.
Use the same installed app path/name and back up Radio Two and its saved data
before upgrading.

## Receiver audio settings (session-only)
In Receiver > Receiver audio settings:
- Tone volume cycles Low, Medium, High (default Medium); affects generated
  tones only. The raw digital buzzer mirror does not have adjustable gain.
- Sub-GHz gate cycles -110, -100, -90, -80, -70 dBm (default -110).
- FM gate cycles 0, 10, 20, 30, 40, 50 dBuV (default 0).
  Gate values are thresholds for sound, not calibrated receive sensitivity,
  RF squelch, carrier identification, field strength or transmit settings.
  Weak measurements remain visible on the meter and graph even if silent.
- FM pause selects 500 (default), 250 or 1000 ms between completed SI4713
  measurements and the next request. Real sample periods also include the
  chip/driver's measurement and readback time.
- Test speaker tone verifies the buzzer independently of radio reception.
  It plays one brief tone at selected volume, even if activity tones are
  muted. A busy speaker reports Speaker busy instead of blocking radio/UI.
- Reset audio defaults resets these choices and turns activity tones on.

On Sub-GHz signal meter and FM level (SI4713), Down toggles activity tones
without leaving the view. FM level Up cycles the FM gate. The right-side
T or M and value indicate tone enabled/muted and the currently selected gate.
OK still opens frequency presets; Left/Right tune; Back stops. On the
Sub-GHz raw listener, the 1.6 controls and dedicated OK sound toggle remain.

## SI4713 tuning
Previously, a tuning input could be ignored while an I2C measurement was
pending. This version retains the latest requested channel, completes the
outstanding readback, and then requests the newest channel if necessary.
Stale-channel measurements are neither displayed as current nor sounded;
one tone decision per verified matching sample. Do not overlap commands.
FM output is still checked off in the receive driver. No changes to RF
power, TX time limits or transmitter behavior.

The SI4713 is a transmitter with signal measurement capability; it does
not demodulate received speech or music. The Flipper sounds synthesized
activity tones for this module, not actual broadcast audio. For the
built-in CC1101, Sub-GHz raw listen still mirrors the sliced digital
demodulator signal. It is not a high-fidelity radio audio path.

## Validation
All ten host test suites and the clean official firmware build pass.
Host UI tests additionally verify gates, volume options, speaker test,
live mute, retry while speaker busy, preferred menu order, FM timing,
deferred tuning and suppression of stale readbacks. Hardware testing
remains pending; the actual SI4713 level, buzzer sound and refresh
performance must be checked on the device.

Compiled FAP 71356 bytes. App 3676 bytes unchanged. Receiver controller
360 B (+8), display model 152 B (+4), stack 4096 B unchanged. No added
worker thread, audio buffers, recording, or SD writes for new settings.

---
## Historical 1.6 reference
The new preferred menu order, live controls and audio settings above
supersede the older menu reference below.

# Radio Two 1.6 — Receiver speaker monitoring
Private hardware-test release for official Flipper SDK 1.5.1, target 7 / API 88.2.

## Quick start
Back up the known-working 1.5 app and apps_data/radio_two. Install the
compiled 1.6 FAP with qFlipper, preferably replacing the prior installed
Radio Two FAP using the same on-device filename and path to avoid duplicate
entries and help preserve any desktop shortcut. The app identity is unchanged.

### Sub-GHz raw listen
1. Open Receiver and select Use internal CC1101.
2. Open Sub-GHz raw listen. The default modulation is FM238 and speaker
   is enabled. RAW means the chip's demodulated digital waveform is routed
   directly to the Flipper buzzer through the official SDK mirror API.
3. Left/right: fine tune to the next or previous 6.25 kHz grid frequency.
   Hold left/right for repeat tuning (100 kHz steps). Up changes operating
   band. Down toggles FM238 / OOK650. OK mutes or re-enables sound; Back exits.
   BUSY means the speaker is owned elsewhere; OK retries when available.
4. Test using a compatible transmitter and signals you are authorized to
   receive. A matching external CC1101 or the verified PINGEQUA Extra-7
   dual-board profile can be selected prior to opening the same listening
   screen. Power off before installing/swapping external modules.
   Use only the correct board profile and one external module at a time.

Sub-GHz raw listening reproduces the CC1101's sliced digital demodulator
output, not an analogue audio waveform, IQ samples or broadcast FM receiver.
Some compatible narrowband FM speech may be intelligible, but data pulses,
noise, harsh sound and distorted or unintelligible audio are normal. Not all
signals or modulation types are supported. No recordings or data capture
are made in this view. It is receive-only. Use a suitable radio to monitor
actual speech or music. See Flipper's documentation:
https://docs.flipper.net/zero/sub-ghz/read (Listening to walkie-talkies).

### Signal activity tones
The receiver menu header indicates Tones ON or OFF. Use Toggle activity
tones to switch the generated sounds on or off for the session (default ON).
Raw listening has its own OK mute and is independent of this toggle.

| Receiver workflow | Sound from the Flipper |
| --- | --- |
| Internal/external CC1101 meter or scan | Short tones with pitch mapped to sampled RSSI |
| SI4713 FM level or scan | Short tones mapped to sampled RNL |
| Dual 2.4 GHz meter/scan | Tones reflecting threshold hits / sampled activity |
| Optional SI4703 FM tuner | Periodic RSSI indicator; actual FM audio remains on the module's own output |
| Compatible CC1101 and NRF24 text listeners | Brief tone for a newly validated message alongside existing vibration |

The tones are indicators, not recovered broadcast or packet audio. The
SI4713 can measure received noise level but provides no demodulated FM
audio. The NRF24 reports threshold activity and addressed packets, not
PCM, voice, music, Wi-Fi or Bluetooth audio. The SI4703 needs separate
audio interface circuitry for live playback on the Flipper buzzer.
Radio Two's existing WAV tone preview is unchanged; it is not PCM playback.
Tones are rate-limited to one attempt per 100 ms with a nominal 50 ms pulse;
actual duration depends on dispatcher timing. Busy speaker is skipped with
no RF interruption. All tones stop when the relevant session stops;
the RAW path stops the asynchronous receiver and removes the speaker mirror
before releasing speaker ownership. Raw listen adds no audio buffers,
recording, worker thread or SD writes.

### Validation
Ten host suites passed, including raw listen source selection for internal,
generic external and dual CC1101, tuning, modulation, mute, speaker contention,
packet alerts, rollover and release ordering. Official clean SDK build and
APPCHK passed. Physical buzzer sound, quality, and dual-radio hardware
interoperability remain to be tested. The existing FM transmitter driver,
FM action mailbox, FM receiver and other chip drivers are unchanged.
No increased transmission power, changed time limits or sweeping TX.

App state 3676 B (unchanged); receiver controller 352 B (+20 B); display
model 148 B (unchanged); stack 4096 B; FAP 69572 B. No new background thread.

---
## Previous version 1.5 notes
The receiver tone/RAW behavior above supersedes the prior silent monitoring
description. The earlier hardware, settings and transmission references
remain applicable.

# Radio Two 1.5 — Dual-radio receiver expansion

Private hardware-test release, official Flipper SDK 1.5.1, target 7 / API 88.2.
Back up the working 1.4 FAP and apps_data/radio_two before installing.
Use qFlipper to install the supplied 1.5 FAP under apps/Tools.
For a source build, run ufbt -c, ufbt, then ufbt launch from radio_two/.

## New receiver features

The user confirmed the internal CC1101 receiver works in version 1.4.
That remains the default. Existing FM transmitter behavior, SI4713 receive
measurements, optional SI4703 audio tuner, message protocol and saved settings
are preserved. The on-screen "Call 911" instruction has been removed; the
FM screen now says "Manual single channel" in its place. About clearly
states that Radio Two is not an emergency service.

A distinct board profile is provided for the PINGEQUA RF Lab Extra-7
NRF24 + CC1101 board layout: shared external SPI, CC1101 CS on PA4 (pin 4),
NRF24 CSN on PC3 (pin 7), NRF24 CE / CC1101 GDO0 on PB2 (pin 6).
**Verify your exact board documentation and markings before using these
options.** Similar-looking boards may have different switching circuits
or pin assignments. Actual board interoperability is not yet verified.
Power off before attaching or removing hardware. Only attach one radio
module at a time. Do not use this profile with an unrelated external board.

| Receiver menu option | Function |
| --- | --- |
| Use PINGEQUA CC1101 | Select the dual-board profile for Sub-GHz meter, scan and compatible message listener. Verifies NRF24 power-down/no auto-ACK and holds its chip select inactive while handing off to the SDK CC1101 driver. |
| Dual 2.4 GHz meter | Receive-only activity indicator, 2400–2483 MHz in 1 MHz steps. L/R tunes, Back exits. |
| Dual 2.4 GHz scan | Receive-only 84-channel sweep, four threshold observations per channel. L/R selects a finished bin, Down opens its meter, OK rescans, Back exits. |
| Dual 2.4 GHz text | Receives addressed RT25 packets on the selected channel; displays latest valid text and packet count; vibrates for new messages. L/R tunes, Back exits. No RF acknowledgements. |

The 2.4 GHz options first verify the CC1101 is idle and its shared GDO0
line is high impedance before driving CE. Then the NRF24 is configured
and checked in receive mode with auto-ACK disabled. Errors stop the
operation; there is no fallback to another radio. The 2.4 GHz receiver
uses the nRF24L01+ RPD threshold (~-64 dBm), not calibrated signal strength.
The displayed percentage is the fraction of recent observations above
that threshold, not actual channel airtime, protocol identification or
a measure of exact field strength. Brief or weak signals can be missed.
The sweep stops and releases the radio at completion.

The RT25 listener requires a separate, compatible test peer. Radio Two
does not provide NRF24 transmission, arbitrary packet capture, or
Bluetooth/Wi-Fi decoding. It uses 1 Mbps reception, a five-byte address
written in SPI order as ASCII RT245, fixed 32-byte payloads, and hardware
CRC16. The application verifies RT25 magic, one-byte length (1–23),
printable ASCII text, zero padding through byte 27, and CRC32 of bytes
0–27 in little-endian order at bytes 28–31. The displayed text is not
authenticated; only the latest valid message is retained in this view.

## Test sequence

1. Without external hardware, repeat the working internal receiver test.
2. Power off, verify the exact board profile, connect the matching board.
3. Open Receiver > Use PINGEQUA CC1101 > Sub-GHz signal meter.
4. Back out; open Dual 2.4 GHz meter. Tune or try the 2.4 GHz scan.
5. Try switching back to the dual-board CC1101 meter. Confirm no hang and
   repeated clean exit. If a receiver reports ERR, record the exact text;
   don't bypass checks or use the wrong board profile.
6. With a separately configured matching test peer, verify RT25 reception.
7. For SI4713 / optional SI4703 tests, power off and swap hardware.
   See the historical 1.4 receiver reference below for those controls.

## Validation and RAM

Ten host test suites passed, including injected hardware failures, register
verification, no NRF24 transmission/auto-ACK commands, RT25 CRC and length,
bounded FIFO processing, shared-line control, mocked UI lifecycle and
all previous protocol and FM regression tests. The official clean SDK
build passed APPCHK. Physical validation of the dual module is pending.
No added background thread, no new persistent radio logs, and the driver
state shares the existing receiver union. Main App state remains 3676 B.
Receiver controller is 332 B (+72 B), view model 148 B (+28 B), plus
native menus. Stack allocation remains 4096 B; FAP is 66044 bytes.

---
## Historical notes from 1.4
The old dual-board limitation below is superseded by the opt-in profile
above. The remaining hardware and controls reference is retained.

# Radio Two 1.4 — Previous receiver expansion notes
Private hardware-test release for official Flipper firmware SDK 1.5.1,
target 7/API 88.2. Install RadioTwo_1.4.fap with qFlipper under apps/Tools.
Retain the last working FAP and back up apps_data/radio_two before testing.
The source builds from radio_two/ with ufbt -c, ufbt, and ufbt launch.

## Receiver menu (new)
Receiver: INT or Receiver: EXT is the selected CC1101 source; it defaults
to internal on each app launch. The source selection is independent of
the existing transmit-mode settings. No hardware is touched when choosing
the source; opening a Sub-GHz feature checks the selected device.
The external board must be detected; no silent internal fallback.

| Feature | Hardware | Controls and limits |
| --- | --- | --- |
| Sub-GHz signal meter | internal CC1101 or detected external CC1101 | L/R 100 kHz tuning steps, Up changes band, OK presets, Back exits |
| Sub-GHz band scan | same | scans 64 approximately evenly spaced points in the selected band; Up changes band; when finished L/R selects a bin, Down opens the meter, OK rescans |
| FM level (SI4713) | existing CJMCU-4713 | L/R 200 kHz channels; measured received noise level (RNL) in dBuV; OK presets; Back exits |
| FM channel scan | existing CJMCU-4713 | samples all 100 Canadian FM channel centers (88.1–107.9 MHz); after completion L/R selects a bin, Down opens level meter, OK rescans |
| FM audio (SI4703) | optional compatible SI4703 crystal-equipped tuner breakout | L/R tune, Up/Down volume (0–15), OK presets, Back exits; audio from module headphone/line output, not Flipper speaker |
| Listen for messages | selected internal/external CC1101 | RT04 compatible messages at 433.92 MHz; remains open until Back; vibrates for new CRC-valid message; displays latest received text; sends finite receipt packets using existing protocol |
| Frequency presets | SD card | three Sub-GHz and three FM slots; select a slot to load into the meter, or Save to record current tuned frequency. From FM Audio, loading an FM slot opens the audio tuner. |
| Use internal / external CC1101 | no immediate bus action | selects source for the three CC1101 receiver workflows |

The CC1101 meter/scan supports 300–348, 387–464 and 779–928 MHz, subject
to the installed device/firmware frequency checks. The 64-point scan is
coarse, not an exhaustive or calibrated spectrum analyzer; brief or narrow
signals can be missed. The requested frequency is displayed, not a claim
of exact oscillator accuracy. Graph cursor initially selects the strongest
sampled bin. Both scanning modes release the radio/reset the chip when
complete. Meter modes continue until Back or a fault.

The SI4713 receiver path uses the documented TX_TUNE_MEASURE function.
It verifies the part, commands zero RF output, measures RNL and checks
zero RF power and the requested frequency after every sample. It cannot
decode FM audio. Neither signal meter nor sweep makes a deliberate RF
transmission. The incoming message listener is distinct: it uses the
existing finite ACK packets, is not a passive-only spectrum monitor, and
only works with compatible Radio Two endpoints. Messages are not
authenticated, and the listener works only while the app and screen are
open. It stores the latest message in the existing editor buffer; use
Save message to retain it on SD after exiting. Vibration notifications
deduplicate repeated checksums for ten seconds.

### Dual NRF24 + CC1101 board
Power off the Flipper before replacing an external board. Do not connect
the CJMCU-4713 or SI4703 at the same time as the dual-radio board. Choose
Receiver > Use external CC1101, then Sub-GHz signal meter. If the driver
cannot detect the CC1101, it reports an error instead of falling back.
Choose Use internal CC1101 to continue with the built-in receiver.
The dual board's switching circuitry and its NRF24 side are not verified
or controlled by this version. NRF24 is a 2.4 GHz packet radio, not an FM
broadcast receiver. Consult the exact board instructions for required
power, mode and controls; never assume an unfamiliar pinout.

### Optional SI4703 FM audio hardware
This experimental driver targets an Si4703 breakout with 32.768 kHz
crystal, SEN pulled high, 2-wire I2C address 0x10, 3.3 V logic and a
headphone/line output (e.g. SparkFun-style evaluation board). Verify
your exact board's labels and schematic before connecting; board
revisions have different pin orders. With power off and no other
external module attached, connect the breakout 3.3V to Flipper pin 9,
GND to pin 18, SDIO/SDA to pin 15, SCLK/SCL to pin 16 and RST to pin 7.
Do not use 5 V logic. SEN must be pulled high by the board as specified.
Audio is on the tuner board's 3.5 mm output, not the Flipper speaker.
Use appropriate headphone/audio cable as the board specifies (on
SparkFun evaluation board the cable doubles as antenna). Defaults to
volume 1 and is muted during tuning. The driver checks ID and STC,
verified channel and releases reset on exit or error. Actual module,
audio quality and board wiring are not physically validated yet.

### RAM and testing
App state grew from 3660 to 3676 bytes on ARM; the receiver controller
is 260 bytes and is allocated only on first use, plus a 120-byte locked
display model and the two native menus. No new background thread or
continuous hardware polling when the receiver view is closed. One
100-byte scan plot, fixed-size six-preset record (26 bytes), no raw IQ,
packet capture archive, or spectrum logging. SD writes occur on explicit
preset save. Existing settings and message formats are unchanged.
The SI4713 transmit driver is byte-for-byte the previous 1.3 driver.

Host tests exercise grids, preset encoding/corruption, notification
deduplication, receive-only SI4713 commands, all 100 FM channels,
optional SI4703 ID/tune/volume/error paths, UI lifecycle and mocked
external detection. They do not prove hardware interoperability,
receiver sensitivity, FM audio quality, RF compliance, or actual
Full Range startup on your module. See BUILD_VALIDATION.txt.

References:
- Flipper Zero official Sub-GHz hardware and frequencies: https://docs.flipper.net/zero/sub-ghz/frequencies
- Flipper SDK devices.h: https://developer.flipper.net/flipperzero/doxygen/devices_8h_source.html
- Silicon Labs/Skyworks AN332, TX_TUNE_MEASURE and TX_TUNE_STATUS
- Silicon Labs AN230 Si4703 programming guide: https://cdn.sparkfun.com/datasheets/BreakoutBoards/Si4703_ProgrammingGuide.pdf
- SparkFun Si4703 board guide: https://learn.sparkfun.com/tutorials/si4703-fm-radio-receiver-hookup-guide/hardware-overview

---

## Previous version notes (1.3; existing FM and digital transmit workflows)
# Radio Two 1.3 — Reliability and FM diagnostics

All three FM modes retain continuous operation with no session-duration
timeout, until manually stopped, view/app exit or a detected fault.
The 1.2 Full Range mode reportedly remained locked/off on the user's
hardware. This build distinguishes an expired arm from a driver fault,
retains the attempted mode and failed readback, and leaves RF settings
and verification unchanged. The cause of the hardware failure is not
yet confirmed; no outdoor range or compliance is claimed.

Text reception now abandons truncated frames after two seconds of silence
to recover on the existing retry, with RT04/ACK4 and RA5 formats unchanged.
Settings, saved messages, presets and completed received WAV files confirm
SD sync/close before reporting success. Conflicting sessions are blocked.
No new external radio module support has been added.

## Installation
Back up your last working FAP and apps_data/radio_two. Install the provided
RadioTwo_1.3.fap via qFlipper in apps/Tools/. The splash and About show 1.3.
To build from radio_two/: ufbt -c, ufbt, ufbt launch.
Official SDK 1.5.1 / API 88.2 / Flipper target 7.

## FM operating modes
| Mode | Chip output command | Session duration | Application purpose |
| --- | --- | --- | --- |
| FM LOCKED | off | n/a | Default; no transmitter session |
| FM NORMAL | 88 dBuV | Until manual stop/fault | Lowest setting; 3.5 m reception target, uncalibrated |
| EMERGENCY | 88 dBuV | Until manual stop/fault | Manual shortcut, not an emergency service |
| FULL RANGE | 115 dBuV | Until manual stop/fault | Maximum specified output, shielded/conducted bench only |

The 3.5 m (11.5 ft) value is a practical target, not a software-enforced
radius. The RF output setting is chip-reported voltage, not radiated power
or field strength. Antenna, receiver, surroundings and feedline affect
distance. Normal mode requires physical verification of reception at the
target. Neither setting establishes Canadian emission compliance.

For Full Range, use a properly shielded or conducted/matched RF test setup
and appropriate measurement equipment, not open-air high-power broadcasting.
The user is responsible for verifying the setup; the app cannot detect or
enforce containment. ISED RSS-210 B.9 specifies 200 kHz maximum occupied
bandwidth and 250 microvolts/m average field strength at 3 m, plus unwanted
emission and certification requirements. See the official standard below.

## Controls
- Open FM control: begins locked. Up cycles LOCKED, NORMAL, EMERGENCY, LOCKED;
  the full-power mode cannot be entered through this cycle.
- The main menu has separate Emergency FM and Full Range (bench) shortcuts.
  Opening either never starts RF. Up from Full Range returns to locked.
- Left/right select one channel at a time (88.1–107.9 MHz, 0.2 MHz steps).
  There is no frequency sweep, automatic retry, or automatic restart.
- OK arms; OK again within ten seconds starts. Full Range explicitly displays
  a shielded-bench warning and its 115 dBuV output setting.
- OK/Down during transmission or startup stops and locks. Back also stops.
  Up during transmission locks rather than switching.
- Stop/lock takes priority over queued tuning inputs. Mode changes,
  I2C/readback error and view/app exit reset the chip and clear the active
  target. There is no FM session-duration timeout, in any transmitting mode.
  The arm window, startup and command timeouts remain. If the dispatcher
  returns after a service gap of at least 2.5 seconds, the driver resets
  rather than continuing; this cannot act during a processor freeze.
  CONT on the active screen indicates continuous operation. If Full Range
  remains off, note the screen: Arm expired means the confirmation window
  elapsed; ERR means a driver fault occurred and RF was reset/locked.
  Readback mismatch shows the requested/reported power or mismatched
  frequency. Record it before leaving the view. Do not bypass the checks.
- Selection and RF session state are RAM-only; no mode or active session
  persists on disk. The session mode and target are latched at startup,
  sent only after identification, explicit RF-off, tune and off readback.
  They are verified again after enable and throughout operation; inconsistent
  mode/power or readback fails closed.
- RF is chip-reported output in dBuV. Cap is antenna tuning code (0.25 pF per
  step). In is input level in dBFS; OVER indicates overmodulation/limiting.
- The SI4713 accepts analogue stereo audio from its own input; no Flipper
  WAV-to-FM or text-to-speech is implemented.

Use verified 3.3 V wiring and only one external board. With power off,
connect SI4713 VIN to Flipper pin 9, GND to pin 18, SDA to pin 15, SCL to
pin 16 and RST to pin 7. Check the breakout's pin labels. Never hot-unplug.
Monitor the equipment throughout operation, especially at the maximum
setting in a shielded/conducted fixture. Do not leave a powered transmitter
unattended. The firmware reset path depends on working wiring and processor
operation. It is not a hardware interlock. If control is lost, power off and
disconnect the module. The absence of a duration cap does not establish
emission compliance or permission to use a frequency. Use 911 or a suitable approved emergency communication service
when available; this app cannot contact emergency services.

Official standards and chip documentation:
- ISED RSS-210 B.9:
  https://ised-isde.canada.ca/site/spectrum-management-telecommunications/en/devices-and-equipment/radio-equipment-standards/radio-standards-specifications-rss/rss-210-licence-exempt-radio-apparatus-category-i-equipment
- Silicon Labs AN332 FM transmitter commands and rated 88–115 dBuV setting.

## Existing scope
Internal CC1101 text, limited experimental internal WAV data transfer,
approximate speaker-tone preview, presets, message library, profiles,
settings and RAM diagnostics remain. External CC1101 detection on the
user's board is unresolved, NRF24, RDS and direct WAV-to-FM are deferred.
The existing dispatcher-deprecation warning and generic widget wrapping
limitation remain. See RELEASE_NOTES.md, RELEASE_CHECKLIST.md and
BUILD_VALIDATION.txt in the source archive.

---

## Historical development log
# Radio Two 1.0 development preview
Not a complete 1.0 release. Based on v0.4, with native retro home screen, 10x10 app icon and one automatic text retry. Existing RT04 wire format retained. Receiver stays active until Back or timeout to permit duplicate acknowledgments. Retry is bounded by the existing 30-second session; no authentication. 

Build on Windows: activate flipper-dev, cd to this directory, run `ufbt`, then `ufbt launch`. SDK compilation and physical testing have not been performed here.

Existing: text edit/load/save, internal CC1101 text TX/RX, CRC32, receipt, mono PCM WAV validation (8–48 kHz). Pending: actual WAV playback, audio transfer, speech synthesis, persistent settings, external CC1101/NRF24 and CJMCU-4713 drivers, RDS. External board pinout and FM analog audio interface unverified. No external GPIO is driven by this preview. Use radio only within applicable regulations.

## Preview 2
Persistent radio mode, retry limit (0–3) and session timeout (30/60/90 seconds). Settings stored on SD with version marker and simple corruption check; invalid files revert to defaults. Writes are not atomic. External CC1101, NRF24 and CJMCU-4713 selections are placeholders only; they do not drive GPIO. Retry count is a maximum within the overall timeout. Audio and actual external drivers remain pending. No SDK compilation or device tests performed.

Preview 3 adds an experimental speaker tone preview of mono PCM WAV files. It estimates zero-crossing frequency and peak amplitude in 50 ms windows; it is NOT PCM playback, intelligible speech synthesis, or an FM audio source. Select a WAV then choose Speaker preview; Back stops it. SDK compilation and hardware testing are outstanding. External drivers and digital audio transfer remain unimplemented.

## Preview 4
Experimental external CC1101 selection now requests the stock firmware device named `cc1101_ext` instead of rejecting the selection. This assumes a standard stock-compatible external CC1101 connection; the dual-radio board pinout, power requirements and device registration have not been verified. Do not connect an unverified board. No custom GPIO mapping or power switching is added. NRF24 and FM remain placeholders. Receiver stays active if the receipt queue is busy, allowing a retry. This is not a complete release and has not been SDK-compiled or hardware-tested.

## Startup crash hotfix
Allocate a model for the custom home view, preserve the widget-owned context, and log startup milestones. Not SDK compiled or hardware tested.

## Stability fix 2
External radio activation is disabled, including saved external selections. Select Internal Sub-GHz or Reset settings. Menu actions and home navigation are deferred to dispatcher ticks to avoid changing views inside input callbacks. Back from the status widget defers radio/audio cleanup. These changes are uncompiled and hardware-untested; they address suspected causes, not a confirmed root cause. Internal radio and speaker preview still require testing.

## Audio compatibility development pass

WAV selection now accepts classic integer PCM mono/stereo, 8/16/24/32-bit,
8–48 kHz. RIFF declared bounds, block alignment, byte rate and whole sample
frames are checked. Stereo is averaged and samples reduced to 16-bit for the
existing tone preview. IEEE float and WAVE_FORMAT_EXTENSIBLE are not supported.
This is not true PCM playback. External drivers remain disabled. SDK compilation
and physical testing have not been performed. The stability fix is not yet
confirmed on hardware.

## Quick access build
Right on the home screen sends the pinned text immediately using the selected supported radio. OK opens the menu, with quick text, audio send status and audio preview first. Load / pin text file stores a snapshot of the text; Pin current text stores the editor contents. Select / pin WAV saves its path and validates it again on restart. Presets are separate from received messages. Quick send audio explicitly reports unavailable: no digital audio transfer or FM driver exists yet. Audio preview remains approximate. External radio modes remain disabled. Source not SDK compiled or hardware tested.

## Experimental WAV transfer (RA5)
Both devices need this build. Select Receive WAV on receiver, then Quick send audio on sender. Uses internal radio only, existing regional restrictions apply. Whole original WAV, no compression, 256 KiB limit, 14 payload bytes per acknowledged record. Timeout is inactivity, retries use existing settings. Partial files removed on normal cancellation; abrupt power loss may leave a partial file. Saved files are received_NNN.wav. Left home shortcut sends audio, Up receives text, Down previews audio. Not SDK compiled or hardware tested. No end-to-end file CRC beyond per-record CRC and sequential offsets. Use short 8 kHz mono 8-bit WAVs for initial tests; throughput is low.

## Communication Dashboard
OK on splash opens dashboard. Existing directional shortcuts apply on dashboard.
Message library: select one of ten numbered slots, then pin text/WAV as before; changes save to active slot. Save active preset explicitly to retry SD writes. Existing quick preset migrates to slot 1 on first launch. Three radio profiles store retry count and timeout, with internal CC1101 only at existing frequency. No RSSI monitor or external driver changes in this build. Digital audio code retained from previous experimental build. SDK compilation and device testing outstanding.

## Performance pass 1
- Reuse idle radio frame for validated text loading (1001-byte local array removed); reject reuse while radio is active.
- Restore active slot directly on startup, without legacy WAV parsing or rewriting the active slot marker. Persist slot 1 after successful first migration.
- Avoid slot writes after cancelled or unsuccessful browsing; cache text file size.
- CRC32 uses a 64-byte nibble table, preserving RT04 and RA5 checksums.
- Text send progress updates every 128 queued bytes instead of 32, plus final update. WAV progress unchanged.
- Constant menu tables and skip silent WAV summary formatting; clear freed audio handle.
- Keep dispatcher queue call, 4096-byte stack, radio timing and hardware behavior unchanged for compatibility.
- Host CRC algorithm checked against zlib for lengths 0 through 1010. No SDK or device benchmark available. No measured heap or timing improvement claimed.
- Test startup with existing slots, cancelled browsing, valid/invalid text loads, text send/receive and retry, WAV preview and transfer, and repeated app entry/exit. Keep previous build as fallback.

## Dual-Band Pass 1
Adds on-demand diagnostics and once-per-second sampled free heap minimum. External drivers remain disabled pending hardware verification. Existing protocol unchanged.

## Dual-Band Pass 2
Adds explicit external CC1101 detection and experimental external text transport using firmware device API. Board must be compatible with standard external CC1101 pinout and already powered; no OTG changes. No silent fallback. WAV remains internal only. NRF24 and FM pending. Hardware and SDK compilation not verified.

## FM Integration Pass 1 (2026-12-24)
Based on the confirmed stable Dual-Band Pass 2. FM identification is isolated
in si4713_probe.c/.h; no additional persistent App fields, heap allocation,
threads, storage writes or startup GPIO activity. All prior transport protocols
and configuration files retain their formats. The new "Check FM chip" radio
settings action does not change the selected radio mode. Status displays use
shorter lines to reduce wrapping. Native widget wrapping is unchanged.

### Wiring (CJMCU-4713 only)
Power off and unplug USB before wiring or removing connections. Use sole
external module, soldered headers and the printed labels:
- Flipper 9 (3V3) -> VIN
- Flipper 18 (GND) -> GND
- Flipper 15 (PC1/SDA) -> SDA
- Flipper 16 (PC0/SCL) -> SCL
- Flipper 7 (PC3) -> RST
- Leave CS/SEN, GP1, GP2, 3Vo, LIN, RIN disconnected for the initial test,
  assuming the breakout has its required I2C pull-ups and CS address bias.
  Do not connect 3Vo to the supply or use 5V. If SCL/SDA is held low, verify
  pull-ups to the correct 3.3 V logic rail before proceeding.
- Do not attach the CC1101/NRF24 board at the same time, or invoke its
  external-radio checks while the FM board is attached (shared expansion pins).

### First test
Launch RadioTwo, open Menu -> Radio settings -> Check FM chip. The app resets
the module, checks only 0x63 and 0x11 (7-bit addresses), and sends the Silicon
Labs AN332 library-ID query (POWER_UP FUNC=15), not FM transmit mode. Expected
result: "FM identified", part 0x0D, actual address and reported revisions.
A valid successful response returns the chip to power-down mode. All exit
paths pulse reset low, return PC3 to high impedance and release I2C. The VIN
supply physically remains connected. No tune, power, audio, or RDS commands
are implemented. The selected FM radio mode does not transmit text or WAV.

If detection fails, record the exact screen including address/status/part.
If no response: verify supply, ground, solder joints, SDA/SCL, RST, pull-ups
and module CS/SEN configuration. Do not move wires while powered. If using
USB to deploy with the board attached, verify the board is on pin 9 (3.3 V),
not pin 1 (5 V). Disconnect immediately if the hardware becomes hot or appears
damaged.

### Validation
Host tests (sibling host_tests/run.sh) passed 11 simulated cases: both I2C
addresses, no ACK, bus held low, write failure, read failure, timeout, chip
error, incorrect part, delayed CTS, full response read failure. Fake HAL
asserts the only command written is the identification query and that the
bus and reset GPIO are cleaned up. They do not validate actual electrical
behavior, firmware exports, full app compilation or peripherals. No Flipper
SDK/physical device available in this workspace. Run ufbt -c / ufbt /
ufbt launch on the established Windows setup.

References:
- https://docs.flipper.net/zero/gpio-and-modules
- https://developer.flipper.net/flipperzero/doxygen/furi__hal__i2c_8h.html
- Silicon Labs AN332, FM/RDS Transmitter POWER_UP FUNC=15 and example
  library ID query: https://cdn.sparkfun.com/assets/6/2/4/7/4/51688066ce395fe358000001.pdf
