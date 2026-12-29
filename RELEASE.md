# Headphone Relay 0.5.0 · Unified preview · build 50.3

The [stable 0.3.6 download](https://github.com/tigobrata/Headphone-Relay/tree/main) is unchanged. This preview extends the unified app to Sonoma. No system audio driver is needed for normal AirPods playback. Adding Live AirPods still requires BlackHole 2ch.

## macOS Sonoma

Build 50.3 targets Apple silicon Macs from M1 onward. [Apple documents Game Mode on Sonoma](https://support.apple.com/en-us/105118) for supported full-screen games. Relay also relies on macOS honoring two Game Mode preferences in the background. Whether that works on Sonoma still needs a hardware test.

- We reproduced the old setup rejection using a simulated 14.7.6 system version. Build 50.3 passed isolated scenarios using 14.0 and 14.7.6 on a Mac running 26.5. They covered first launch, Off, removal, missing audio metadata and retry. The tests also rejected simulated Intel hardware and macOS 13.
- We checked the minimum OS in five app bundles and all 11 architecture slices across eight executables, including the uninstaller. The build used local Zig and LLVM tools. The linker warned about newer host system libraries. A deployment target check cannot establish runtime compatibility.
- For [issue #1](https://github.com/tigobrata/Headphone-Relay/issues/1), useful confirmation would include the Mac chip, macOS version, build shown in About and whether Relay reports a Game Mode signal with stereo AirPods selected. For Live users, whether **Set Up Ableton** finishes is a separate check. Please omit personal details and logs.

## Measurements

The audio monitor in this download matches the [37.17 preview](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#switching-and-pauses) byte for byte. We rebuilt the route guard and Game Mode helpers for Sonoma. The earlier timing and power tests describe the earlier build. This preview adds no buffer block or new Bluetooth target. There is no new key-to-ear measurement.

We rebuilt the optional banner helper for Sonoma. In earlier tests on one Mac, the helper registered for Game Mode changes and Notification Center window events. A first trial sent a redundant Close while the alert was fading. After adding a 700 ms guard for duplicate events, two Game Mode On alerts had one successful Close each. The system logged removal 52 ms and 40 ms after storing the alerts. The second test deliberately ignored the mode-change trigger to test the window event alone.

These times describe Notification Center logs. They do not measure screen visibility or audio latency. We used an instrumented temporary process with Accessibility access. The packaged helper still needs testing under its own permission after login. We did not observe a separate Off banner. Code tests exercised both titles, stale state, changed processes and unrelated actions. Matching is limited to known English and Portuguese labels.

## Checks and limitations

- Native Apple silicon and Rosetta tests covered all five valid combinations of installed routes and operating mode, including temporary release, relaunch, lock replacement, Off and unsafe preference files. These are isolated simulations.
- In an isolated home folder, the simulated Mac-only setup, On, Off and removal never invoked the audio device tools. Separate trials intentionally refused startup, failed device creation and cancelled authorization. Switching back from Universal Only after a forced monitor failure preserved the previous mode. A failed optional setup could be retried.
- All 38 isolated upgrade cases passed, including upgrades from 0.3.6 and the two earlier unified previews. A separate Mac-only upgrade test covered 50.2 with Relay on and off. We verified the native menu actions and checkmarks on Apple silicon and Rosetta. The installer and matching uninstaller were exercised in temporary home directories with operating-system changes stubbed. A signed earlier filter was upgraded there. Changed files and unexpected links were rejected.
- The app and uninstaller are ad hoc signed. Apple hasn’t notarized this download. The software relies on macOS behavior that can change.
- Real handoff, capture behavior, per-app Bluetooth timing and longer battery operation need testing on each setup. Regular Mac output may move to speakers when AirPods disconnect. Keep the dedicated Live AirPods device selected in Live for silent handoff.

## Versions in this download

| Component | Source file | Version | Build |
| --- | --- | --- | --- |
| App and menu bar | `panel.plist` | 0.5.0 | 50.3 |
| Audio monitor | `monitor.plist` | 0.3.7 | 37.17 |
| Optional banner filter | `banner.plist` | 0.3.1 | 33 |
| Game Mode session | `session.plist` | 0.3.7 | 37.10 |

Ableton setup checks the monitor version and build. The matching uninstaller checks the exact contents of the app before allowing removal.

Run `python3 -I -B checks/release.py` from the repository root to compare the source, ZIP and release documentation.
