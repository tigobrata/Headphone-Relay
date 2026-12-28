# Headphone Relay 0.5.0 · Unified preview · build 50.2

The [stable 0.3.6 download](https://github.com/tigobrata/Headphone-Relay/tree/main) is unchanged. This preview changes setup, the operating mode selector and recovery. No system audio driver is needed for normal AirPods playback. Adding Live AirPods still requires BlackHole 2ch.

## Measurements

The monitor, route guard, Game Mode observer and session in this download match the [37.17 preview](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#switching-and-pauses) byte for byte. That build’s timing, power and queue tests describe the same audio components. This preview adds no buffer block or new Bluetooth target. There is no new key-to-ear measurement.

The optional banner helper is identical to build 50.1. On one Mac, the helper registered for Game Mode changes and Notification Center window events. A first trial sent a redundant Close while the alert was fading. After adding a 700 ms guard for duplicate events, two Game Mode On alerts had one successful Close each. The system logged removal 52 ms and 40 ms after storing the alerts. The second test deliberately ignored the mode-change trigger to test the window event alone.

These times describe Notification Center logs. They do not measure screen visibility or audio latency. We used an instrumented temporary process with Accessibility access. The packaged helper still needs testing under its own permission after login. We did not observe a separate Off banner. Code tests exercised both titles, stale state, changed processes and unrelated actions. Matching is limited to known English and Portuguese labels.

## Checks and limitations

- Native Apple silicon and Rosetta tests covered all five valid combinations of installed routes and operating mode, including temporary release, relaunch, lock replacement, Off and unsafe preference files. These are isolated simulations.
- In an isolated home folder, the simulated Mac-only setup, On, Off and removal never invoked the audio device tools. Separate trials intentionally refused startup, failed device creation and cancelled authorization. Switching back from Universal Only after a forced monitor failure preserved the previous mode. A failed optional setup could be retried.
- All 36 isolated upgrade cases passed, including build 50.1 with Relay on and off. We verified the native menu actions and checkmarks on Apple silicon and Rosetta. The installer and matching uninstaller were exercised in temporary home directories with operating-system changes stubbed. A signed earlier filter was upgraded there. Changed files and unexpected links were rejected.
- The app and uninstaller are ad hoc signed. Apple hasn’t notarized this download. The software relies on macOS behavior that can change.
- Real handoff, capture behavior, per-app Bluetooth timing and longer battery operation need testing on each setup. Regular Mac output may move to speakers when AirPods disconnect. Keep the dedicated Live AirPods device selected in Live for silent handoff.

## Versions in this download

| Component | Source file | Version | Build |
| --- | --- | --- | --- |
| App and menu bar | `panel.plist` | 0.5.0 | 50.2 |
| Audio monitor | `monitor.plist` | 0.3.7 | 37.17 |
| Optional banner filter | `banner.plist` | 0.3.1 | 32 |
| Game Mode session | `session.plist` | 0.3.7 | 37.9 |

Ableton setup checks the monitor version and build. This test uses monitor 0.3.7 build 37.17 and keeps the Game Mode helper from 37.9.

Run `python3 -I -B checks/release.py` from the repository root to compare the source, ZIP and release documentation.
