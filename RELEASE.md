# Headphone Relay Universal 0.4.0 experimental

This branch is for compatibility testing. [Headphone Relay 0.3.6](https://github.com/tigobrata/Headphone-Relay/tree/main) is the latest stable release. The [0.3.6 checkpoint](https://github.com/tigobrata/Headphone-Relay/tree/stable-0.3.6) preserves the Ableton version.

## Uninstaller checks

The uninstaller checks the installed edition against the files from the same download. Copies containing altered, extra or linked files were rejected in disposable directories. Simulated installation tests covered interrupted removal, busy outputs, repeated removal and preservation of backups. A real uninstall on a production Mac was not performed. Rebuild the companion for a locally built app with the following command.

    python3 -I -B Uninstaller/package.py "../UniversalBuild/Headphone Relay Universal.app" ../With-Uninstaller.zip

## Versions in this download

**0.4.0 · Experimental · build 40.1.** Click the version below the switch or choose About from the application menu or Settings. The visible version, channel and build come from the installed app’s metadata. The About update leaves the audio binaries unchanged and includes a rebuilt uninstaller for this exact copy.

Use **0.4.0** for support requests. The app and its helpers have separate version numbers. The table lists the four bundles inside the listening app. The ZIP also includes **Uninstall Headphone Relay Universal 0.4.0** as a separate application.

| Component | Source file | Version | Build |
| --- | --- | --- | --- |
| App and menu bar | `panel.plist` | 0.4.0 | 40.1 |
| Audio monitor | `monitor.plist` | 0.4.0 | 40 |
| Optional banner filter | `banner.plist` | 0.4.0 | 40 |
| Game Mode session | `session.plist` | 0.3.0 | 30 |

The Game Mode session keeps its own version. Its bundle ID is specific to Universal.

Run `python3 -I -B checks/release.py` from the repository root to compare the source, ZIP and release documentation.

## How source selection works

The monitor and Game Mode observer share one source policy. An app has to be writing to the running, output-only relay device or its BlackHole member. The relay checks the dedicated device membership, system defaults, stereo AirPods route, active writers and application identities. A source restriction can narrow eligibility. Unknown identities and competing bundle IDs fail closed. Multiple instances sharing a bundle ID can mix.

A window alone cannot start Game Mode. Only the app producing the stream can extend a listening session while editing. If an app uses a separate rendering process, its window may not match the audio process. The optional banner filter checks the focused source, the relay session and competing games.

For supported system recording at 48 kHz, the controller remembers the owner’s process and bundle ID in memory. A different process arriving on the AirPods does not prove that the transition succeeded. Lost ownership, a call or handoff triggers recovery. An unrecognized recorder may still capture both sources.

## Local checks

- Ran 12 C test programs natively and under Rosetta on one Apple silicon Mac. Simulated Live, Logic Pro, FL Studio, a browser and an unlisted app. Checked shared devices, focus, missing identities, manual restrictions, handoff, mic priority, interrupted recording and rollback.
- Ran lifecycle, Game Mode, filter, switch and login-item tests against isolated homes and service fixtures. The preview refuses a prior monitor and partial installations with protected state.
- Checked inactive Core Audio device membership on a Mac. An unused private aggregate remained inactive while its BlackHole member was running.
- Verified app signatures on both architectures where included. The extracted preview refused the installed stable version during read-only checks. A modified test bundle failed validation.
- Kept the standard queue at 1,024 frames with 512-frame input and output blocks at 48 kHz. A synthetic one-block delay repeated 20 times caused 20 short reads with only a 512-frame queue and zero with the ordinary queue. Longer stalls can still cause dropouts.

## Before promoting the preview

Test the installed app on clean Macs, including microphone approval, login, reset and removal. Verify real foreground and background playback in each target app, parallel writers, plugin hosts, phone takeover, reconnects, native and translated hosts, 44.1 and 48 kHz, long sessions and real screen recordings. Measure sound at the ear separately before making a latency claim.

The build uses Zig CC and LLD with ad hoc signing. Development and testing used AI assistance. Apple has not notarized this download. Independent review, Developer ID signing, notarization and testing on older supported systems remain outstanding. Local automated checks cannot guarantee security.
