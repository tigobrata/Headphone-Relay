# 0.3.1 source preview

## What changed

One native window shows the current monitoring state and one switch. Setup, handoff, recording, optional automation, recovery and uninstall live in Settings. Closing the window leaves the login service alone. The recording preflight now checks the running monitor identity. Update recovery reports its backup folder. Removing an optional helper that never changed the global preferences leaves a later change by another user alone.

The monitor remains at 0.3.0. The software queue target at 48 kHz with 512-frame input and output blocks is 1,024 frames, about 21.3 ms. This covers the queue alone. It excludes Bluetooth, Live, plug-ins and output hardware.

## Evidence and limits

- The native tests exercise stereo, rate changes, clock drift, timing, silence, focus, microphone priority, interrupted connections, recording receipts, banner matching and helper lifetime. A two-process test passed 6,200 blocks without losing a block. Deliberately late callbacks can still exhaust the queue.
- Disposable fixtures exercise first install, repeated On and Off, cancellation, rollback, record protection, login items, altered receipts and removal. Service, authorization and device changes are simulated.
- An offscreen AppKit check rendered onboarding, on, off and recording states and exercised On → Off → On with an isolated service. Physical clicks and a complete login cycle still need a clean-Mac check.
- The unchanged monitor was used with Live 12 and stereo AirPods on an Apple silicon Mac running macOS 26.5. One 171-second background playback sample had two short callbacks. One all-system recorder test no longer showed a second copy delayed by roughly 40 ms with recording mode prepared.
- There is no universal timing, recorder or device compatibility guarantee. The optional Game Mode behavior relies on macOS implementation details. The banner filter can miss banners or affect a matching alert. Manual iPhone selection may be necessary.

## Before distributing an app

Build on a clean Mac using the Apple toolchain. Verify the supported system versions, real first-run permissions, login persistence, updates, power cycling, low storage, interrupted operations and removal on independent hardware. Exercise all optional features, competing games, multiple users, background playback and capture. Confirm the default audio devices and other apps remain intact.

For a downloadable release, verify ownership and licensing, give users a private reporting channel, sign all components with an appropriate Developer ID, notarize and staple the final package, and validate a quarantined download and rollback. The local build is ad hoc signed. This source preview does not establish those distribution guarantees.
