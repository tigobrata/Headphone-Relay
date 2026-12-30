# Headphone Relay 0.3.6 · Latest stable for Mac

The recommended Ableton release is on `main`. [Lower latency](https://github.com/tigobrata/Headphone-Relay/tree/experimental-lower-latency) and [Universal](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal) are experimental. The [unified preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified) includes Studio Reference. All preview downloads are separate from this stable app. Stable describes the recommended build. It remains ad hoc signed, without Apple notarization.

## What changed

Download the Mac ZIP, move the app to Applications and run Set Up. The menu bar icon opens a single row showing the app name, state and switch. Opening or dismissing it leaves audio alone. When the menu bar is crowded, right-click the app in the Dock to reach the same switch. The controls start at login with the window closed. Turning off audio leaves them available. This version uses the same audio monitor and Game Mode components as 0.3.2.

One setup installs the monitor, automatic Game Mode requests and recording protection. A fresh monitor stays off until Game Mode setup succeeds. The panel checks the preferences, the running services and a recent observer report. The On and Off switch persists across logins. Older installations use Set Up to finish migrating. A missing driver or declined approval leaves a retry path.

The ordinary listening queue is unchanged. The software target at 48 kHz with 512-frame input and output blocks is 1,024 frames, about 21.3 ms. This excludes Bluetooth, Live, plug-ins and output hardware.

## Uninstaller checks

The uninstaller checks the installed edition against the files from the same download. Copies containing altered, extra or linked files were rejected in disposable directories. Simulated installation tests covered interrupted removal, busy outputs, repeated removal and preservation of backups. A real uninstall on a production Mac was not performed. Rebuild the companion for a locally built app with the following command.

    python3 -I -B Uninstaller/package.py "../RelayBuild/Headphone Relay.app" ../With-Uninstaller.zip

## Versions in this download

**0.3.6 · Stable · build 36.1.** Click the version below the switch or choose About from the application menu or Settings. The visible version, channel and build come from the installed app’s metadata. The About update leaves the audio binaries unchanged and includes a rebuilt uninstaller for this exact copy.

Use **0.3.6** for support requests. The app and its helpers have separate version numbers. The table lists the four bundles inside the listening app. The ZIP also includes **Uninstall Headphone Relay 0.3.6** as a separate application.

| Component | Source file | Version | Build |
| --- | --- | --- | --- |
| App and menu bar | `panel.plist` | 0.3.6 | 36.1 |
| Audio monitor | `monitor.plist` | 0.3.2 | 32 |
| Optional banner filter | `banner.plist` | 0.3.0 | 30 |
| Game Mode session | `session.plist` | 0.3.0 | 30 |

Setup checks for monitor 0.3.2 when it verifies an existing installation. Changing its version label alone would break that check.

Run `python3 -I -B checks/release.py` from the repository root to compare the source, ZIP and release documentation.

## Latency tests

Earlier hardware trials used stereo AirPods Pro, BlackHole 2ch, an Apple M4 Pro, macOS 26.5 and Live 12.1.11 running under Rosetta at 48 kHz with 512-sample blocks. The following results come from development builds on one Mac.

The playback clock estimates delay by taking the Core Audio output estimate, adding the relay queue and subtracting the change in Bluetooth timing. This assumes the other parts of the output path stay constant. The direct route and the relay can differ in other ways, so treat this as an estimate for steady playback.

| Step | Calculation | Result |
| --- | --- | ---: |
| Direct output | (7,680 device frames + 512 output frames) ÷ 48 frames/ms | 170.7 ms |
| Relay queue after the fix | 1,024 frames ÷ 48 frames/ms | +21.3 ms |
| Change in Bluetooth timing | 30 ms − 150 ms | −120 ms |
| Estimated relay playback | 170.7 + 21.3 − 120 | **72 ms** |

The estimated reduction is 98.7 ms, about 58%. The clock rounds its display to the nearest 5 ms, so it can show about 70 ms. These figures exclude additional processing delays in the Live set.

- **Bluetooth.** We checked fresh Core Audio Bluetooth in-ear delay events against Live playback and the Game Mode signal. The connected idle baseline was 150 ms. On three starts the reported delay passed through 60 ms and reached 30 ms. It returned to 150 ms between plays. Two starts took roughly six and five seconds to reach 30 ms. Other readings occurred during the transition. A short session can end at 60 ms or go back to 150 ms before reaching 30 ms.
- **Software queue.** Early runs saw 6,926 and 10,500 frames queued after the clock change, or 144.3 and 218.8 ms. After the fix the queue held at 1,024 frames, or 21.3 ms. One run had a short read at startup and none in the following 25 seconds. The shipping monitor retains that queue target. A missed callback can still cause a glitch.
- **Direct output.** A separate Core Audio device reading was 7,680 frames (160 ms), plus a 512-frame buffer (10.7 ms). This explains why the direct route displayed about 171 ms. That device estimate covers a different part of the path from the Bluetooth events. Comparing 171 ms with 30 ms would overstate what the tests show.
- **Scope.** These measurements do not establish end-to-end delay, acoustic latency or a guaranteed result on a different Mac. The 120 ms reduction compares Bluetooth readings only. It does not include software buffering or the time it takes Game Mode to engage. No external microphone or MIDI trigger measured the complete path.

To repeat the Bluetooth check, use the [timing tool](Kit/Components/Optional/Live%20AirPods%20Game%20Mode/Check%20Latency.command) bundled in the built app. Keep other Bluetooth headphones idle. Compare a fresh reading before Play, during sustained playback and after the request ends. The tool reads local system logs. If macOS provides no new event, the result is unknown. A Game Mode banner alone cannot confirm latency.

## Evidence and limits

- Native tests exercise stereo, rate changes, clock drift, timing, silence, focus, microphone priority, interrupted connections, recording receipts, banner matching and helper lifetime. A two-process test passed 6,200 blocks without losing a block. Deliberately late callbacks can still exhaust the queue.
- Disposable fixtures exercise first install, repeated On and Off, cancellation, rollback, altered receipts, stale helper reports, restoration of preferences and removal. Service, authorization and device changes are simulated.
- Offscreen AppKit tests rendered onboarding, On, Off and incomplete setup. A native AppKit test opened and dismissed the compact control without a power request. Only the switch inside changed the isolated service from On to Off and back. The test rejected repeated clicks during an update and kept the full window hidden. The Dock menu switched the same isolated service, rejected stale actions and offered only the window during recovery. The login item tests covered installation, removal and protection of unrelated files. On one Mac, 0.3.3 registered an item that the menu bar had no room to display. With 0.3.4 the Dock icon and action appeared with the panel closed. The menu bar icon became visible after positioning it closer to the clock on that Mac. The app does not force a position on other Macs.
- A simulated Core Audio graph exercises capture onset, a short status dropout, direct output, recording stop, handoff, mic use, another BlackHole reader, a stalled transition, shutdown and crash recovery. Real-world automatic recording transitions, initial overlap or gaps and compatibility with other recorders remain unverified.
- Earlier hardware testing used Live 12 and stereo AirPods on an Apple silicon Mac running macOS 26.5. One 171-second background playback sample had two short callbacks. A manually prepared single path removed the earlier delayed copy in one recording. These were earlier builds.
- Game Mode behavior relies on macOS implementation details. The optional banner filter can miss banners or affect a matching alert. Manual iPhone selection may be necessary.

## About the download

Development and testing used AI assistance. The public ZIP was fetched without credentials, compared byte for byte with the build and extracted. The ad hoc signatures and read-only status check passed locally, including the Rosetta status check. Changing a bundled script caused the launcher to reject the modified test copy. Gatekeeper did not approve this build for trusted distribution.

The stable release uses the unchanged 0.3.2 audio components with a new launcher compiled with Zig CC and linked with LLD. The optional source build uses Apple’s tools and may produce different bytes.

## Before wider distribution

Build on a clean Mac using the Apple toolchain. Verify the supported system versions, real first-run permissions, login persistence, updates, power cycling, low storage, interrupted operations and removal on independent hardware. Exercise all optional features, competing games, multiple users, background playback and capture. Confirm the default audio devices and other apps remain intact.

For a notarized release, verify ownership and licensing, give users a private reporting channel, sign all components with an appropriate Developer ID, notarize and staple the final package, and validate a quarantined download and rollback. The public release is ad hoc signed. A fresh downloaded first launch, login, helper permissions and real recording transitions still need independent testing.
