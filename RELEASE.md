# Headphone Relay 0.5.0 · Unified preview · build 50.9

The [stable 0.3.6 download](https://github.com/tigobrata/Headphone-Relay/tree/main) is unchanged. This preview extends the unified app to Sonoma. No system audio driver is needed for normal AirPods playback. Adding Live AirPods still requires BlackHole 2ch.

## macOS Sonoma

Starting with build 50.3, the preview targets Apple silicon Macs from M1 onward. [Apple documents Game Mode on Sonoma](https://support.apple.com/en-us/105118) for supported full-screen games. Relay also relies on macOS honoring two Game Mode preferences in the background. Whether that works on Sonoma still needs a hardware test.

- We reproduced the old setup rejection using a simulated 14.7.6 system version. Build 50.3 passed isolated scenarios using 14.0 and 14.7.6 on a Mac running 26.5. They covered first launch, Off, removal, missing audio metadata and retry. The tests also rejected simulated Intel hardware and macOS 13.
- We checked the minimum OS in five app bundles and all 11 architecture slices across eight executables, including the uninstaller. The build used local Zig and LLVM tools. The linker warned about newer host system libraries. A deployment target check cannot establish runtime compatibility.
- For [issue #1](https://github.com/tigobrata/Headphone-Relay/issues/1), useful confirmation would include the Mac chip, macOS version, build shown in About and whether Relay reports a Game Mode signal with stereo AirPods selected. For Live users, whether **Set Up Ableton** finishes is a separate check. Please omit personal details and logs.

## Measurements

Monitor 37.21 processes stereo samples after queue recovery. It uses no additional buffer block. The shorter automatic route, ordinary Mac output and direct capture do not pass through the EQ. There is no new key-to-ear measurement.

The profile uses six Q 1.4 filters. The 25 ms transition smooths the switch without a lookahead buffer. The filter coefficients and transition match build 50.8. The only DSP change is a fixed gain increase for both sides.

| Rate | Gain recovered | EQ trim before filters | Hear Original vs Off |
| --- | ---: | ---: | ---: |
| 44.1 kHz | +0.47 dB | −4.03 dB | −4.65 dB |
| 48 kHz | +0.49 dB | −4.01 dB | −4.63 dB |

For each rate we summed the absolute impulse response, bounded the remaining tail and set the scale for a **−0.10 dBFS worst-case sample peak** with input samples within ±1. The test drives both channels with opposite full-scale signs in reverse impulse order. Both reached that bound. The pink-noise match differed by less than 0.004 dB. Hear Difference reproduced the matched subtraction exactly. No dynamic gain, compressor or lookahead was added.

Digital samples and reconstructed peaks differ. With inputs normalized to 0 dB true peak, the highest estimated peak in four synthetic tests at both rates was −2.41 dBTP (8× windowed sinc). An intentionally overloaded pattern at +4.39 dBTP input still produced +1.77 dBTP at 48 kHz. Relay cannot repair an overloaded mix or guarantee what happens after Bluetooth encoding. Check true peaks on your master.

Five of eleven ANC level profiles informed a fit. The remaining six assessed each candidate. The selected candidate reduced mean RMS deviation from 1.55 to 1.01 dB across those six curves (40 Hz–6 kHz, centered at 500–1500 Hz). These are comparisons to [published EQ suggestions](https://github.com/jaakkopasanen/AutoEq/blob/7ae0f56d53074872b028649617a22bbb4232feb7/results/INDEX.md) from one dataset. The levels and fit are proxies. It cannot establish individual accuracy or replace in-ear measurements. [Profile sources](NOTICES.md#studio-reference)

We rebuilt the optional banner helper for Sonoma. In earlier tests on one Mac, the helper registered for Game Mode changes and Notification Center window events. A first trial sent a redundant Close while the alert was fading. After adding a 700 ms guard for duplicate events, two Game Mode On alerts had one successful Close each. The system logged removal 52 ms and 40 ms after storing the alerts. The second test deliberately ignored the mode-change trigger to test the window event alone.

These times describe Notification Center logs. They do not measure screen visibility or audio latency. We used an instrumented temporary process with Accessibility access. The packaged helper still needs testing under its own permission after login. We did not observe a separate Off banner. Code tests exercised both titles, stale state, changed processes and unrelated actions. Matching is limited to known English and Portuguese labels.

## Checks and limitations

- 50.8 separates the comparison and difference controls and checks for external readers before displaying a warning.
- 50.7 adds Hear Difference to Live and the preview. The stereo monitor subtracts the corrected sample from the matched original with no extra gain. The existing switch fade lasts 25 ms.
- 50.6 keeps Studio Reference available when Live opens both sides of BlackHole. The route guard remains active. A separate virtual reader, system capture or tap still suspends correction.
- 50.5 changes route selection and the panel. Selecting Studio Reference during the shortest route requires a confirmed switch. Correction waits for the route guard and a fresh check of the Live setup and AirPods. Tests covered both directions, cancellation, capture, handoff and failed restoration.

- 50.4 passed in-memory DSP comparisons on arm64 and x86_64. Each simulated eight hours at 48 kHz, with 5,399 state changes and zero missing frames under matched clocks. Pink-noise match differed by less than 0.004 dB. This does not predict Bluetooth performance.
- Build 50.9 checks the signed monitor against known previous builds during upgrades. The app and uninstaller ship together.

- Native Apple silicon and Rosetta tests covered all five valid combinations of installed routes and operating mode, including temporary release, relaunch, lock replacement, Off and unsafe preference files. These are isolated simulations.
- In an isolated home folder, the simulated Mac-only setup, On, Off and removal never invoked the audio device tools. Separate trials intentionally refused startup, failed device creation and cancelled authorization. Switching back from Universal Only after a forced monitor failure preserved the previous mode. A failed optional setup could be retried.
- In build 50.3, all 38 isolated upgrade cases passed, including upgrades from 0.3.6 and the two earlier unified previews. A separate Mac-only upgrade test covered 50.2 with Relay on and off. We verified the native menu actions and checkmarks on Apple silicon and Rosetta. The installer and matching uninstaller were exercised in temporary home directories with operating-system changes stubbed. A signed earlier filter was upgraded there. Changed files and unexpected links were rejected.
- The app and uninstaller are ad hoc signed. Apple hasn’t notarized this download. The software relies on macOS behavior that can change.
- Real handoff, capture behavior, per-app Bluetooth timing and longer battery operation need testing on each setup. Regular Mac output may move to speakers when AirPods disconnect. Keep the dedicated Live AirPods device selected in Live for silent handoff.

## Versions in this download

| Component | Source file | Version | Build |
| --- | --- | --- | --- |
| App and menu bar | `panel.plist` | 0.5.0 | 50.9 |
| Audio monitor | `monitor.plist` | 0.3.7 | 37.21 |
| Optional banner filter | `banner.plist` | 0.3.1 | 33 |
| Game Mode session | `session.plist` | 0.3.7 | 37.10 |

Ableton setup checks the monitor version and build. The matching uninstaller checks the exact contents of the app before allowing removal.

Run `python3 -I -B checks/release.py` from the repository root to compare the source, ZIP and release documentation.
