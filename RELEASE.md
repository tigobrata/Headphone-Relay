# 0.3.4 Mac beta

## What changed

Download the prebuilt app, move it to Applications, then run Set Up. The menu bar button toggles the same persistent On and Off switch while another app stays in front. If the menu bar is crowded, right-click the app in the Dock to reach the same switch. The login item starts both controls with the window closed. Turning off audio leaves them available. This beta uses the same audio monitor and Game Mode components as 0.3.2.

One setup installs the monitor, automatic Game Mode requests and recording protection. A fresh monitor stays off until Game Mode setup succeeds. The panel checks the preferences, the running services and a recent observer report. The On and Off switch persists across logins. Older installations use Set Up to finish migrating. A missing driver or declined approval leaves a retry path.

The ordinary listening queue is unchanged. The software target at 48 kHz with 512-frame input and output blocks is 1,024 frames, about 21.3 ms. This excludes Bluetooth, Live, plug-ins and output hardware.

## Evidence and limits

- Native tests exercise stereo, rate changes, clock drift, timing, silence, focus, microphone priority, interrupted connections, recording receipts, banner matching and helper lifetime. A two-process test passed 6,200 blocks without losing a block. Deliberately late callbacks can still exhaust the queue.
- Disposable fixtures exercise first install, repeated On and Off, cancellation, rollback, altered receipts, stale helper reports, restoration of preferences and removal. Service, authorization and device changes are simulated.
- Offscreen AppKit tests rendered onboarding, On, Off and incomplete setup. The native menu bar button switched On → Off → On with an isolated service, rejected repeated clicks during an update and kept the panel hidden. The Dock menu switched the same isolated service, rejected stale actions and offered only the window during recovery. The login item tests covered installation, removal and protection of unrelated files. On one Mac, 0.3.3 registered an item that the menu bar had no room to display. With 0.3.4 the Dock icon and action appeared with the panel closed. The menu bar icon became visible after positioning it closer to the clock on that Mac. The app does not force a position on other Macs.
- A simulated Core Audio graph exercises capture onset, a short status dropout, direct output, recording stop, handoff, mic use, another BlackHole reader, a stalled transition, shutdown and crash recovery. Real-world automatic recording transitions, initial overlap or gaps and compatibility with other recorders remain unverified.
- Earlier hardware testing used Live 12 and stereo AirPods on an Apple silicon Mac running macOS 26.5. One 171-second background playback sample had two short callbacks. A manually prepared single path removed the earlier delayed copy in one recording. These were earlier builds.
- Game Mode behavior relies on macOS implementation details. The optional banner filter can miss banners or affect a matching alert. Manual iPhone selection may be necessary.

## About the download

Development and testing used AI assistance. The public ZIP was fetched without credentials, compared byte for byte with the build and extracted. The ad hoc signatures and read-only status check passed locally, including the Rosetta status check. Changing a bundled script caused the launcher to reject the modified test copy. Gatekeeper did not approve this build for trusted distribution.

The beta uses the unchanged 0.3.2 audio components with a new launcher compiled with Zig CC and linked with LLD. The optional source build uses Apple’s tools and may produce different bytes.

## Before wider distribution

Build on a clean Mac using the Apple toolchain. Verify the supported system versions, real first-run permissions, login persistence, updates, power cycling, low storage, interrupted operations and removal on independent hardware. Exercise all optional features, competing games, multiple users, background playback and capture. Confirm the default audio devices and other apps remain intact.

For a notarized release, verify ownership and licensing, give users a private reporting channel, sign all components with an appropriate Developer ID, notarize and staple the final package, and validate a quarantined download and rollback. The public beta is ad hoc signed. A fresh downloaded first launch, login, helper permissions and real recording transitions still need independent testing.
