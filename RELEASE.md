# Headphone Relay 0.3.7 · Experimental lower latency

[0.3.6 is the latest stable build](https://github.com/tigobrata/Headphone-Relay/tree/main). This test is specific to Ableton Live. It uses the same app identity, monitor, login items and Game Mode setup. Keep one version per Mac.

## What changed

**Test Lower Latency** temporarily replaces BlackHole with the selected AirPods as the only member of Live AirPods. The regular monitor can no longer read the Live signal, so it releases its output. The bundled guard requests Game Mode until the test ends. The guard checks the current playback endpoint, process and device activity. It closes the route on loss of the selected output and uses a local receipt to recover the original device. Normal monitoring still needs BlackHole.

The test can hold the AirPods during pauses. A handoff ends the test. Select the AirPods again on the Mac to resume normal monitoring. Expect possible interruptions when entering or leaving a test. Keep important sessions on 0.3.6.

## Latency tests

We tested the installed 0.3.7 guard for 27 seconds on one Apple silicon Mac. Live’s audio engine was running with the transport stopped. Live was the only output client on the selected stereo AirPods. Game Mode engaged. The route returned to BlackHole, Game Mode switched off and the defaults, 48 kHz rate and 512-frame buffer were unchanged.

| Run | Bluetooth readings during the run | Time from first event to 30 ms |
| --- | --- | ---: |
| Normal monitoring, Live playing | 155 → 60 → 54 → 30 ms | 16.6 s |
| Early seven-second test, Live stopped | 161 → 60 ms | Never reached |
| 0.3.7 test, Live stopped | 165 → 60 → 58 → 30 ms | 22.2 s |

These are macOS Bluetooth reports. Both normal monitoring and the new route reached 30 ms. The runs used different material and durations. A 30 ms Bluetooth report does not measure total key-to-ear delay. Compare the same notes and passage at the same settings after each path settles. An acoustic timing reference is still required.

The regular software queue targets 1,024 frames at 48 kHz, about 21.3 ms. Skipping this stage does not guarantee an equal reduction in key-to-ear or playback delay. [Stable measurements and assumptions](https://github.com/tigobrata/Headphone-Relay/blob/main/RELEASE.md#latency-tests)

## Handoff and queue tests

- On the test Mac we started a second, silent output client on the same AirPods. Within 0.21 seconds of that start the test had ended and the normal BlackHole route was back. Game Mode switched off. Output selection, rate and buffers stayed unchanged. This measured how long the app took to yield to another Mac client. The time it takes an iPhone to take over and return remains unmeasured.
- The [queue test](Kit/Components/Source/test_offset.c) placed an impulse in each of 512 positions on each stereo channel. With 849 or 1,024 frames available just before a read, the impulse appeared 337 or 512 samples later than a same-block pass through. At 48 kHz those offsets are **7.02 and 10.67 ms**. The first 512 frames of the reported depth include the block being read. The 512-frame control had zero offset. All 3,072 impulses arrived on the correct channel on native and Rosetta builds.
- These offsets isolate the software queue. Time between callbacks, Bluetooth, plug-ins and acoustic output are outside this test. Subtracting the whole 21.3 ms queue target from a playback estimate would overstate what we verified.

## Evidence and limits

- Native and Rosetta tests used a simulated audio graph. They covered device loss, changes during connection, headset mic use, competing apps, receipt checks, recovery and repeated supported capture transitions without a second output.
- Isolated AppKit tests exercised the Dock menu, cancellation, Off and On, handoff after restoration, child interruption and recovery. Setup, login, Game Mode and removal tests used isolated fixtures.
- A clean local build and ad hoc signature checks passed. The download keeps the 0.3.6 monitor and Game Mode binaries. Only the app executable, metadata, guide and signature record changed, plus one new guard. The local toolchain used Zig CC and LLD. Apple’s build tools can produce different bytes.
- Actual phone switching, voice calls, automatic screen capture, output timing during sustained playing, heavy sessions, first launch after download and independent clean-machine testing remain open. No Apple notarization or independent security audit.

## Uninstaller checks

The uninstaller checks the installed edition against the files from the same download. Copies containing altered, extra or linked files were rejected in disposable directories. Simulated installation tests covered interrupted removal, busy outputs, repeated removal and preservation of backups. A real uninstall on a production Mac was not performed. Rebuild the companion for a locally built app with the following command.

    python3 -I -B Uninstaller/package.py "../RelayBuild/Headphone Relay.app" ../With-Uninstaller.zip

## Versions in this download

**0.3.7 · Experimental · build 37.1.** Click the version below the switch or choose About from the application menu or Settings. The visible version, channel and build come from the installed app’s metadata. The About update leaves the audio binaries unchanged and includes a rebuilt uninstaller for this exact copy.

Use **0.3.7 experimental** for support requests. The app and its helpers have separate version numbers. The table lists the four bundles inside the listening app. The ZIP also includes **Uninstall Headphone Relay 0.3.7** as a separate application. The route guard is a signed executable inside the app.

| Component | Source file | Version | Build |
| --- | --- | --- | --- |
| App and menu bar | `panel.plist` | 0.3.7 | 37.1 |
| Audio monitor | `monitor.plist` | 0.3.2 | 32 |
| Optional banner filter | `banner.plist` | 0.3.0 | 30 |
| Game Mode session | `session.plist` | 0.3.0 | 30 |

Setup checks for monitor 0.3.2 when it verifies an existing installation. Changing its version label alone would break that check.

Run `python3 -I -B checks/release.py` from the repository root to compare the source, ZIP and release documentation.
