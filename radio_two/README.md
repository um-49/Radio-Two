# Radio Two 1.24

**Developed by TuringMindset**

Copyright (C) 2026 TuringMindset. Licensed under GNU GPLv3 only
(`GPL-3.0-only`). See [LICENSE](../LICENSE).

An independent Flipper Zero radio utility for experimentation, local
communications, signal monitoring, and appropriate controlled RF testing.

Radio Two was designed with inexpensive, connected external hardware in mind.
Compatible, affordable modules extend the Flipper's capabilities; the built-in
CC1101 is sufficient for the basic Sub-GHz functions.

**Special thanks to friends and the developers of the Flipper Zero.**

## Before first use

**Open Radio Two for the first time in a non-urgent situation.** The optional
11.5-second intro animation and splash screen can delay access to the controls.
Press OK during the animation to skip directly to the dashboard. Enable
**Radio settings > Quick start** to bypass both startup screens on subsequent
launches. Radio Two is not an official emergency communications service and
does not connect to emergency services.

## Install

1. Back up your current Radio Two FAP and the SD card's
   `/ext/apps_data/radio_two/` directory.
2. Connect the Flipper Zero by USB and open qFlipper.
3. Copy the provided `RadioTwo_1.24.fap` to `/ext/apps/Tools/`.
   Replace/remove an older copy of Radio Two to avoid duplicate entries.
4. Disconnect safely. On the Flipper, open Applications > Tools > Radio Two.
5. Verify **Radio Two 1.24** on the splash screen or in About.

Built against official SDK 1.5.1 (target 7, API 88.2). The splash, About and
FAP metadata display 1.24. This release is based on 1.16.9,
with the compact GPLv3 legal notice added to the existing About screen.
Radio, audio and receiver workflows are unchanged.

### Build and launch from source (Windows)

Extract the source archive. From an Anaconda Prompt (adjust the path to the
actual location of the extracted source):

```bat
conda activate flipper-dev
cd /d "G:\App Projects\RadioTwo_1.24\radio_two"
ufbt -c
ufbt
ufbt launch
```

If you already built the current sources, `ufbt launch` is sufficient to
build if needed and install/launch with the device connected. The standalone
FAP requires no local compiler. The build outputs `dist/radio_two.fap`.
The bundled intro assets are ready; regenerating them is optional.

## Main features

| Feature | Notes |
| --- | --- |
| Text edit, load, save, preview and pin | Up to 1,000 text bytes; plain text |
| CC1101 text TX/RX | Internal or compatible external CC1101 at 433.92 MHz, subject to firmware and local rules |
| Quick send and message listener | CRC-checked messages, acknowledgment and continued listening |
| Audio-file transfer | Original WAV/FLAC bytes, internal CC1101, 1.69 MB maximum |
| Audio selection and speaker tone preview | WAV, FLAC or MP3, 108 MB maximum; compressed sources need a PCM sidecar |
| FM control | SI4713 module with Normal, Emergency and shielded/conducted Full Range bench profiles |
| Receiver | Sub-GHz measurement/scan/raw listening, FM level/scan, optional tuner, compatible NRF24 receive features |
| Presets and profiles | Ten text/audio slots, three radio selection profiles, six receiver frequency presets |
| Diagnostics | Current free heap, sampled minimum heap, app state, radio status |
| Startup | Optional animated intro, intro music, Quick start, replay |
| About | Version, developer, supported hardware and acknowledgments |

The lower-left pineapple, key and lock marks are decorative only. They do not
indicate encryption, authentication or the current RF state.

## Session operation: no session-duration limit

- FM transmission stays active until stopped, the view/app exits, or a
  hardware/control fault occurs; all previously implemented FM modes retain
  continuous operation.
- Text transmission continues paced retries while waiting for a confirmed
  receipt. A verified acknowledgment completes the send. Back cancels it.
- Receive text and the Receiver message listener remain active until Back.
  Each complete message is checksum-validated and acknowledged. Neither
  inactivity nor old 30/60/90-second preferences end a session.
- Audio-file sends continue paced packet retries until receipt or cancellation.
  Receive audio waits for a sender, keeps incomplete transfers open, and
  continues listening after saving a file. Back stops the session and removes
  an incomplete receive file. Completed files are kept.
- Receiver meters and raw listeners remain available until manually closed;
  a one-pass scan naturally finishes its sweep and holds the results.
- A completed message/file send or audio preview ends normally. The app does
  not continuously resend successful deliveries.

The old configurable session cutoff and finite retry counts have been removed.
Intervals used to pace retries (3 seconds for text receipts, 1.5 seconds for
file-record receipts), resynchronize truncated frames, and recover from
hardware errors are **not session time limits**. FM's two-OK, ten-second
arming window is a pre-transmission confirmation safeguard and remains. Chip
command deadlines, firmware regional restrictions and fail-closed hardware
checks remain. Radio shutdown after a detected fault is intentional.

Operate only on authorized frequencies and within applicable RF requirements.
The app cannot guarantee regulatory compliance or prevent interference.
Monitor active transmitting equipment and stop if it interferes or fails.

## Audio files and storage

Both limits are decimal MB, applying to the **whole original file**:

| Format | Select for preview | Transfer |
| --- | --- | --- |
| WAV | 108,000,000 bytes (108 MB) | 1,690,000 bytes (1.69 MB) |
| Native FLAC | 108,000,000 bytes | 1,690,000 bytes |
| MP3 | 108,000,000 bytes | Not supported |

There are separate Select / pin WAV, Select / pin FLAC and Select / pin MP3
menu items. The selected path is saved to the active preset. Files are checked
for their size and header at selection and again when opened; they are streamed
from SD, not loaded wholesale into RAM. The audio transfer limit is enforced
on both sender and receiver. A file just over either cap is rejected.

### Speaker preview (not full-fidelity PCM playback)

The internal speaker currently provides an approximate monophonic **tone
preview** based on signal amplitude and zero crossings. It is not a
full-bandwidth audio player and should not be expected to reproduce intelligible
speech, stereo music or original instrument timbres.

- Direct preview accepts conventional integer PCM WAV at 8–48 kHz, mono or
  stereo, 8/16/24/32-bit.
- FLAC, MP3 and WAV files outside this direct PCM subset can be selected.
  For their speaker preview, prepare a compatible PCM sidecar on your PC with
  FFmpeg. The Flipper does not include native FLAC/MP3 decoding in this build.
  The original file remains selected and unchanged.
- With FFmpeg installed, from the source archive root run, for example:

  ```bat
  python tools\prepare_preview.py "G:\Music\example.flac"
  python tools\prepare_preview.py "G:\Music\example.mp3"
  ```

  The helper produces `example.flac.preview.wav` or
  `example.mp3.preview.wav` (8 kHz, mono, 8-bit integer PCM). It rejects
  outputs over 108 MB; a very long compressed file may need to be shortened.
  Copy the original and sidecar into the same folder on the Flipper SD card.
  Select the **original**, then choose Tone preview. The sidecar is located
  automatically. Back stops the preview; the helper does not modify the source.
- A sidecar is not required to send a FLAC or WAV file. Only the original
  audio file is transferred. MP3 is selection/preview only.

This design retains the lightweight existing audio engine and avoids large
codec working buffers in the Flipper's limited RAM.

### Send WAV/FLAC

1. Use Radio settings > Internal Sub-GHz on both devices. Install 1.24 on
   both, particularly for FLAC and for files larger than previous limits.
2. On the receiving device choose Receive audio.
3. On the sending device select/pin a WAV or FLAC under 1.69 MB, then choose
   Send audio (internal) or use the dashboard's Left shortcut.
4. Wait for confirmation. The receiver writes original bytes incrementally
   to `/ext/apps_data/radio_two/received_NNN.wav` or `.flac`.
5. Back cancels a pending transmission or stops reception.

This is an experimental low-rate, acknowledged digital link using 14-byte
payload records, packet CRC and sequential file offsets, not FM audio.
It does not provide encryption or end-to-end authentication. It is best suited
to very short files. With the existing pacing, a maximum-sized transfer can
take **many hours** (around 8.4 hours at the theoretical 56 B/s payload rate,
potentially longer with retransmissions and radio/SD overhead). No maximum
throughput, range or delivery is guaranteed. Keep sufficient SD space and
monitor the equipment; power loss can leave an incomplete file.

## Text and dashboard

- Use Create / edit message or Load / pin text file to prepare up to 1,000
  bytes. Save message creates a numbered text file on the SD card.
- Pin current text or select a text file to save a quick-send preset.
- Use Send current text / Quick send text and Receive text on the other device.
- Dashboard: Right quick sends text; Left sends the selected WAV/FLAC;
  Up opens text receive; Down opens speaker tone preview; OK opens the menu.
- Text and audio are not sent on the FM carrier through the file-transfer menu.
  Radio Two's RT04/ACK4 text protocol is CRC-checked, not encrypted.
- Radio profiles now save radio selection instead of retired retry/time limits.
  Legacy profiles load as internal CC1101; newly saved profiles use the new
  format. Old settings records remain readable.

## Supported hardware

Connect or disconnect external hardware only with power off and verify the
exact board pinout and logic voltage before connecting it.

| Hardware | Implemented software profile |
| --- | --- |
| Built-in Flipper CC1101 | Sub-GHz measurement/scan, raw listening, text TX/RX, audio-file transfer |
| CJMCU-4713 / SI4713 | FM analogue-input transmission, receive-level measurement and scan |
| Compatible external CC1101 | Sub-GHz text and receiver functions; requires appropriate wiring/firmware device support |
| PINGEQUA Extra-7 (CC1101 + NRF24L01+) | Compatible dual-board layout; CC1101 receive and 2.4 GHz receive-only meter/scan/text |
| Optional SI4703 | FM tuning and signal indication; actual demodulated audio is on the module's audio output |

Prior user testing confirmed the working setup; not every external board
profile has been physically verified. No universal pinout, range or board
compatibility is claimed. The dual-board profile checks safe device handoff.
NRF24 operation is receive-only, with no automatic ACK or radio TX payload.

### FM control

The SI4713 takes analogue audio at its own audio input; SD files and text are
not routed directly into that input. FM control opens locked by default.
Use Up to cycle locked/Normal/Emergency modes, Left/Right to choose a single
channel, then OK to arm and OK again within ten seconds to start.
During operation press OK, Down or Back to stop and lock. Full Range (bench)
is a separate menu entry and is intended only for properly shielded or
conducted, matched RF testing in an appropriate environment.
The 3.5 m/11.5 ft normal-mode target is not a guaranteed/enforced radius.
Range and compliance must be verified using real measurements; output
settings are chip commands, not measured radiated field strength.

### Receiver and sound

Use Receiver to select internal or compatible external Sub-GHz, SI4713
level/scan, optional SI4703 tuner, or compatible dual-board options.
The built-in receiver supports Sub-GHz, not conventional FM broadcast
reception. The SI4713 reports receive levels/noise, not demodulated audio.
The raw CC1101 listener can mirror the demodulator to the buzzer but is
not a general-purpose voice or music receiver. Activity tones indicate
measurements, not recovered broadcast audio.

The Sub-GHz signal meter starts muted. Down enables/disables the supplied
looping melody; Left/Right tunes, Up selects the band, OK opens presets.
Receiver audio settings controls generated tone volume and gates.

## Startup, credits and saved data

- Quick start ON bypasses intro animation and static splash; OFF restores
  the selected intro and music choices.
- Startup intro OFF skips the animation but retains the static splash if
  Quick start is OFF. Intro music ON/OFF is independent.
- Replay intro is available when radio/audio sessions are idle.
- The original user-composed music and looping meter melody, animation,
  subtle corner marks, and About credits are retained.
- Data, selected paths, settings, saved text and received files are under
  `/ext/apps_data/radio_two/`. Back up that folder before upgrading.
- The app does not automatically start transmitting when opened.

## Validation and release checklist

Built using the official SDK; APPCHK passed. Thirteen host test suites pass,
including the old radio, receiver, intro and protocol tests plus exact file
size boundaries, header recognition, streaming WAV metadata and prolonged
rollover-safe retry pacing. Tests use mocks for hardware and do not verify
actual RF performance, a full-length on-air file transfer, or compressed
playback on the device. Test this version in a non-urgent setting:

- Open About and check 1.24; verify startup skip and Quick start.
- Start a text receiver, wait over 90 seconds, then send a short test message.
  Start a send before the other receiver; verify receipt after multiple
  retries and that Back cancels promptly.
- Select files at, just below and just above the announced limits.
- Transfer a tiny WAV and FLAC; compare received file bytes with the originals.
  Verify cancellation removes incomplete files but preserves completed ones.
- Verify WAV tone preview and a FLAC/MP3 sidecar; stop with Back.
- Confirm the previously working FM and receiver workflows in your
  appropriate test environment, including stop/lock.

The previous FAP and saved data are the rollback option. Historical development notes, if consulted separately, are not the current operating instructions.


## License and legal disclaimer

The About screen includes the copyright notice, GPLv3-only license and
redistribution information, location of the full license, and a brief
no-warranty/liability notice. The full license is in LICENSE; the complete
legal disclaimer follows.

Radio Two is free and open-source software, licensed under the **GNU General
Public License version 3 only (GPL-3.0-only)**. You may use, study, modify and
redistribute it in accordance with the license. If you distribute a modified
version or a compiled FAP, comply with the GPLv3 requirements (including
providing corresponding source and retaining appropriate notices). A complete
unchanged copy of the GPLv3 is in [LICENSE](../LICENSE); the separate
[DISCLAIMER.md](../DISCLAIMER.md) repeats the responsible-use notice below. The source archive
includes build and asset-generation files.

Radio Two is an independent, experimental radio utility for Flipper Zero,
developed by TuringMindset. It is not affiliated with, approved by, or
endorsed by the makers of Flipper Zero, radio-module manufacturers,
regulatory authorities, or emergency-services organizations.

### Warranty and liability

Radio Two is supplied as-is, without warranties or guarantees, to the
extent permitted by applicable law. The authors and contributors make no
assurances regarding safety, reliability, accuracy, compatibility,
availability, RF performance, range, reception, delivery of messages,
fitness for a particular purpose, or regulatory compliance.

The warranty disclaimer and limitation of liability in sections 15–17
of the GNU General Public License version 3 apply. To the extent permitted
by applicable law, the copyright holders and contributors disclaim
liability for losses, injury, property damage, data loss, interference and
other harm arising from use, inability to use, misuse, operation,
distribution or modification of Radio Two, as provided by those sections.
Nothing in this notice purports to exclude liability that cannot lawfully
be excluded or to limit rights granted under the GPLv3.

### Operation and modification

Radio frequency transmission and reception may be regulated. Users and
operators are responsible for determining and observing the laws,
authorization, equipment requirements, frequency, power, emissions and
other conditions that apply in their jurisdiction and circumstances.
Software settings alone do not establish compliance. Use appropriate
equipment, verify module pinouts and electrical compatibility, and
monitor experimental transmission. Stop operation if it causes
interference or unsafe behavior. Full Range (bench) is intended for
properly shielded or conducted testing in an appropriate environment.

Radio Two is not an official emergency communication service, certified
distress beacon, or substitute for established emergency communication
systems. Do not rely on this app as the sole means of obtaining emergency
assistance. No successful transmission, reception or response is guaranteed.

Modified versions and third-party hardware are not tested, supported or
endorsed by the original developer merely because they can be used with
Radio Two. Modifiers and distributors are responsible for their own
changes, representations and compliance obligations. The original
developer does not assume responsibility for independent modifications
or unlawful or unsafe operation, to the extent permitted by applicable law.

This notice is informational. It does not impose additional license
restrictions on copying, modification, use or redistribution otherwise
permitted by GPLv3, and is not a substitute for the full license text.
See [LICENSE](../LICENSE) for the controlling license terms.

