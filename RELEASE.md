# 0.3.2 source preview

## What changed

One setup installs the monitor, automatic Game Mode requests and recording protection. A fresh monitor stays off until Game Mode setup succeeds. The panel checks the preferences, the running services and a recent observer report. The On and Off switch persists across logins. Older installations use Set Up to finish migrating. A missing driver or declined approval leaves a retry path.

The ordinary listening queue is unchanged. The software target at 48 kHz with 512-frame input and output blocks is 1,024 frames, about 21.3 ms. This excludes Bluetooth, Live, plug-ins and output hardware.

## Evidence and limits

- Native tests exercise stereo, rate changes, clock drift, timing, silence, focus, microphone priority, interrupted connections, recording receipts, banner matching and helper lifetime. A two-process test passed 6,200 blocks without losing a block. Deliberately late callbacks can still exhaust the queue.
- Disposable fixtures exercise first install, repeated On and Off, cancellation, rollback, altered receipts, stale helper reports, restoration of preferences and removal. Service, authorization and device changes are simulated.
- An offscreen AppKit check rendered onboarding, On, Off and incomplete setup and exercised On → Off → On with an isolated service.
- A simulated Core Audio graph exercises capture onset, a short status dropout, direct output, recording stop, handoff, mic use, another BlackHole reader, a stalled transition, shutdown and crash recovery. Real-world automatic recording transitions, initial overlap or gaps and compatibility with other recorders remain unverified.
- Earlier hardware testing used Live 12 and stereo AirPods on an Apple silicon Mac running macOS 26.5. One 171-second background playback sample had two short callbacks. A manually prepared single path removed the earlier delayed copy in one recording. These were earlier builds.
- Game Mode behavior relies on macOS implementation details. The optional banner filter can miss banners or affect a matching alert. Manual iPhone selection may be necessary.

## Before distributing an app

Build on a clean Mac using the Apple toolchain. Verify the supported system versions, real first-run permissions, login persistence, updates, power cycling, low storage, interrupted operations and removal on independent hardware. Exercise all optional features, competing games, multiple users, background playback and capture. Confirm the default audio devices and other apps remain intact.

For a downloadable release, verify ownership and licensing, give users a private reporting channel, sign all components with an appropriate Developer ID, notarize and staple the final package, and validate a quarantined download and rollback. The local build is ad hoc signed. This source preview does not establish those distribution guarantees.
