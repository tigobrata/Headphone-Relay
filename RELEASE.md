# Headphone Relay 0.3.7 · Experimental lower latency

[0.3.6 is the latest stable build](https://github.com/tigobrata/Headphone-Relay/tree/main). The automatic audio route is specific to Ableton Live. The manual Game Mode request also covers apps using the AirPods directly. It uses the same app identity, login items and Game Mode setup. Keep one version per Mac.

## Switching and pauses

**Build 37.17** keeps the normal Core Audio callback budget and the existing 512-frame buffer. The shorter path already holds Game Mode during pauses. A new check cancels the switch if the AirPods output stops running just before the device change. The app still waits for a quiet moment to change paths. Once macOS accepts a switch there can be an interruption.

**Force Game Mode** keeps the request active with stereo AirPods selected, even without Live playback. This option starts unchecked. It can reduce repeated mode changes, but a cold audio stream still needs to start. It never opens a silent stream on its own. Clearing the option returns to automatic operation. A short route that is already active keeps its own request. Use **Off** to stop Relay completely or **Release for iPhone** to hand off. [Apple describes the CPU, GPU and Bluetooth effects of Game Mode](https://support.apple.com/en-us/105118).

### Hardware checks on one Mac

We used an Apple silicon Mac on macOS 26.5, AirPods Pro 2, stereo at 48 kHz and 512 frames. The checks sent digital silence. These results measure the Mac’s timing. They cannot establish how long a listener would hear a gap or the delay from a key strike to sound.

| Test | Result |
| --- | --- |
| Change from a virtual output to cold AirPods | Longest callback intervals of 1,600, 1,618 and 1,606 ms |
| Same change with AirPods already streaming | 125, 100 and 106 ms |
| Return to the virtual output | 28–34 ms across the six changes |
| Switch Game Mode on with the same stream open | Three 10-second windows had 3, 1 and 2 callback intervals over 16 ms |
| Keep Game Mode on after it settled | Zero intervals over 16 ms across three 10-second windows. The longest interval was 10.79 ms |

The route tests changed only a temporary private Core Audio device with one output at a time. Both paths showed a sample-clock discontinuity at the switch. Warm tests kept a second silent output open to model an active monitor. Production already checks for a warm output before attempting the short path. The cold trials deliberately tested a worse starting condition. Neither the installed Live output nor either project was switched in this check. On one cold trial the monitor’s shared-bus safety status was still clearing when the final check ran. The private device was removed, the original settings were verified and the monitor returned to idle. The active-stream comparison used the same open device throughout. A new Live task ended the run during a fourth hold window. Only completed windows were counted.

**Power.** With AirPods selected and no active sound stream, we compared the session helper across eight windows in the order off, on, on, off, on, off, off, on. Each window sampled whole-Mac power 26 times at half-second intervals after a 2.4-second settling period. On AC power, the Mac averaged 26.50 W off and 26.84 W on. Paired differences ranged from −0.71 W to +2.08 W and changed sign. Background load varied. This short check cannot establish a battery-life cost for either the Mac or the earbuds.

**Banners.** The opt-in filter now watches Game Mode changes for every app while Relay is on. The login helper requires Accessibility. It checks Notification Center for a matching title and Close action for up to 4.25 seconds after a change. It never changes notification preferences. In a temporary test with access, Notification Center logged removal of two Game Mode On banners. A separate Off banner was absent in those runs. Off matching was checked in code. The revised helper still needs a login-session test under its own permission. A banner may flash or be missed. Re-enable the filter explicitly to switch from the earlier, narrower behavior.

### Timing tests in software

- The timestamps from 10 seconds around a mode change and 10 settled seconds drove the actual monitor queue with a simulated, regular 48 kHz input. We tested eight input phases on Apple silicon and Rosetta. On the mode change the reader jumped forward 5–6 times with the normal queue and 4 times with one extra block. During the settled window neither queue jumped. On switching Game Mode off, a separate six-second replay ran short by 5,598–6,131 frames cumulatively with the two-block queue. This simulated source kept producing data even though the hardware received only silence. The extra block would add 10.67 ms. We kept the normal queue.
- In four paired hardware clock traces we simulated an output delay of 6 ms at 22 points in each trace. At the later callback timing from local build 37.16, 88 of 88 delayed callbacks passed the scheduled output timestamp. At normal timing the count was 0 of 88. Both reported zero short reads. Passing a timestamp measures lost scheduling margin. An audible dropout under real CPU load remains unverified.
- A separate 16 ms source stall caused a 512-frame gap in two of four windows with either timing. A larger queue could help more severe input stalls but did not recover output timing margin. The shorter path bypasses this queue.
- We checked both architectures for stale monitor reports, missing output at the last check, failed callback teardown, silent pauses, release, recording conflicts, and interference from another app. These checks used simulated devices. Actual iPhone behavior and recording app compatibility depend on the user’s setup.

## What changed

**Build 37.17** retires the 37.16 timing experiment. The app and monitor use the system deadline. An uncertain callback teardown exits the private process before it can release memory in use.

**Build 37.16** (retired local experiment) tried to pick up a newer audio block by reading closer to the output deadline. Live keeps its 512 samples at 48 kHz. The shorter route and the wireless setting stay the same. The monitor asks Core Audio to use half the normal callback time for its own stereo output when it opens. The request ends when the stream closes or the process exits. A failed open, late output or short read disables this request for subsequent opens in the same process. It never tightens Live’s own deadline. A busy Mac may handle shorter deadlines less reliably. If Core Audio cannot confirm cleanup, the monitor can exit. Its login item normally restarts it, which may briefly interrupt monitoring.

**Silent timing checks.** With the same AirPods Pro 2 output clock, the test client received its callback about 5.3 ms later at the same scheduled output time. A replay of the unmodified queue at matched start times selected a newer 512-frame block in two of four timing windows. The other two showed no change. Those windows are timing samples, not a probability estimate. No physical key or acoustic measurements were made with this change. The Bluetooth report settled at 30 ms. The transport tests under checks/radio run offline and are excluded from the app. No 15 ms receiver mode is included.

**Build 37.15** can recognize two short groups of separated sounds on the same Live output. Each group needs at least four observed hits spanning at least 1.35 seconds. The monitor requires quiet between hits, advancing audio blocks and a clean pause after each group. Switching still requires foreground Live, verified Game Mode ownership, and all the usual microphone, recording and handoff checks. A late callback during confirmation revokes the new evidence. If detections are too close together or the system misses a check, the existing rules still apply.

**Simulated short notes.** At 48 kHz and 512 samples, build 37.14 had a Game Mode request but made zero switches across 56 paired patterns per architecture. Build 37.15 switched and restored in all 56. Another 180 timings per architecture varied the monitoring interval, note spacing and initial offset. The shorter route became available in all 180 on 37.15 and none on 37.14. The controls used one or two simulated Live clients on Apple silicon and Rosetta. The tests verify availability and restoration. They cannot establish speed at the ear. The shorter route itself, Game Mode helpers and buffer remain unchanged. No new Bluetooth or acoustic result is available.


**Build 37.14** can keep Live on the shorter path when another app plays only through the separate built-in speaker selected for Mac sound effects. The route guard checks the other app’s output while the AirPods remain selected. It never selects a speaker. Another app sending sound to the AirPods still ends the short route.

To compare with 37.13, use the same Live session at 48 kHz and 512 samples. Wait for **✓ Lower latency**. If your Mac already plays alerts through its built-in speaker, check whether a short sound there interrupts playback. For a control, play something through the AirPods in another app. Expect the shorter route to end. Stop playback before quitting the preview. Quit returns to the regular path. Off silences Live on this output.

**Simulated alerts.** With 512 frames at 48 kHz we tested 144 sequences per architecture across one or two Live sessions. Build 37.13 left the shorter route on the first observation of an unrelated app playing only on the separate effects speaker. Build 37.14 kept the shorter route through that event in all 144. This included 108 sequences with a simulated macOS recording. The route returned to standard monitoring when the AirPods left or a conflict followed. A separate set of 304 pause and resume sequences gave the same decisions and request times as 37.13.

Build 37.14 used the monitor and Game Mode observer from 37.13. The change prevents an unnecessary switch under these conditions. It does not shorten the audio path further, and we have no new wireless or key-to-ear measurement. These device and application tests ran in simulation.

**Build 37.13** wakes the monitor when the first audible block arrives after a focused edit. It also checks for resumed audio, a different output, recording, microphone activity, loss of focus and a stopped session before requesting a route change. If the status update fails, the monitor tries to remove the previous quiet report and retries on its next control tick. A failed removal or a note arriving after the final check can still race the switch.

**Pause and resume simulations.** At 48 kHz and 512 samples, with one or two Live clients, all 152 uninterrupted pauses per architecture qualified. The panel observed the full 1.2 s confirmation after 1,200–1,210 ms instead of 1,520 ms in build 37.12. The guard still waits another 400 ms. In 80 cases with a change during the last checks, 37.12 began 64 switches and 37.13 began none. A separate ten-second pause test signaled the first resumed block once. These tests use a simulated device and clock on Apple silicon and Rosetta. They measure when the app can request the switch. Device setup time, Bluetooth delay and key-to-ear latency require physical tests.

**Build 37.12** fixes a case where short notes in Live could miss Game Mode after another app gave up the AirPods. The monitor waits for several distinct sounds from Live and the observer checks for another note on the same output before requesting Game Mode. A request can still take several seconds. The buffer, recording path and handoff behavior are unchanged. This affects when Game Mode is requested. There is no measured reduction in the delay of an individual note once Game Mode has settled.

**Short-note simulations.** At 48 kHz and 512 samples we simulated another app releasing the AirPods during three patterns in Live. We tried 32 ms sounds every 1 s or 1.325 s and 220 ms sounds every 0.5 s. On each architecture, 37.11 requested Game Mode in 0 of 60 runs, and 37.12 in 60 of 60. With one note per second the median request came 3.54 seconds after release. This is the time to request Game Mode for subsequent audio. Actual Bluetooth timing can change later. In 24 separate tests with a long enough pause, the shorter path connected and restored. A pair of taps never triggered it in 24 checks. No Mac audio or Bluetooth device was involved in these simulations.

**Build 37.11** adds an optional **Force Game Mode** request for stereo AirPods. It is off by default. This is separate from changing the Live audio path. The same observer handles both modes. Normal automatic playback, editing and recording checks stay in place. A manual request alone cannot authorize a change of audio device.

**Manual tests.** On each architecture, 200 simulated runs covered native playback with no Live process, selected and app-specific outputs, competing sessions, phone release, mono or unsupported formats, timeouts and removal of the request. We also exercised the local file lock and wake mechanism in separate processes. The previous physical test used Live as the only client on a single-member device. We have no native browser or third-party plug-in latency measurement for this feature.

**Automatic timing after shared audio.** Each architecture ran 504 synthetic cases in which Live kept playing while another app released the AirPods. The median wait to request Game Mode fell from 2.865 seconds in 37.10 to 0.880 seconds in 37.11. The longest wait fell from 5.385 to 1.040 seconds. The new build requested sooner in 452 cases. In 52 it took up to 625 ms longer while checking for new sound. The solo check still starts at 350 ms. Stable 0.3.6 could request Game Mode during the overlap. This is a startup measurement. It does not change the delay of individual notes once the route settles.

**Ending playback.** We also simulated a release with 1.8 seconds of Live audio remaining. In 37.10 all 24 of its 40 requests came after Live went quiet. In 37.11 all 40 came during playback. When only half a second remained, 37.11 made no request in 40 cases. The results matched on both architectures.

**Build 37.10** can recover from a few short reads as the standard output starts. Previously, even one missing frame could keep that opening on standard monitoring for the whole session. The monitor still reports all misses. It accepts up to ten short reads in the first 940 output blocks, about ten seconds, followed by at least 12 seconds of clean audible progress. The panel then needs another normal five-second playback update and a quiet edit with Live in front. Silence alone cannot qualify. New misses after startup rule out this attempt.

**Testing with simulated audio.** For each architecture, we replayed 472 scenarios through the monitor, Game Mode observer, app and guard. On Apple silicon and under Rosetta, builds 37.9 and 37.10 both switched and restored in all 12 clean controls per architecture. After an isolated startup miss or a burst of ten, 37.9 switched in 0 of 40 eligible cases per architecture and 37.10 switched in all 40. In the 420 remaining cases neither build entered the shorter route. Those cases included interrupted playback, stalled callbacks, changed output, capture, and fresh misses. We also drove the actual input and output callbacks with synthetic samples and confirmed the recovery with one and ten missing blocks.

**A first miss during the pause.** We also injected the first short read just after the quiet report, just before the switch or while the guard was checking the output. In each architecture, 37.9 proceeded in all 24 cases. Build 37.10 stopped all 24 before changing the output. It now reports the first miss immediately. In a separate test we forced one status update to fail. The next control tick replaced the stale status. Repeated disk failures can still leave a stale report until the age limit expires.

**What improves.** The short path can become available in more sessions. Once it is active, these changes save no additional milliseconds. We kept the 512-sample setting and the existing audio processing. These tests simulated the devices. Actual handoff, recording and key-to-ear timing still need a hardware check.

**Build 37.9** checks that the replacement Game Mode helper has initialized before the app switches to the shorter route. The standard monitor stays in place during this check. Launch acceptance alone used to allow the switch. A slow or failed launch could leave a gap between helpers. This build retains the 37.8 audio path and buffer settings. A check that the helper started cannot guarantee continuous Game Mode or a particular wireless delay.

**Switch tests.** We used simulated Live sessions and delayed helper launches on Apple silicon and Rosetta. Each architecture ran the same cases. In 37.8 the route changed before the replacement was ready in all 48 delayed cases. In 37.9, 36 launches finished in time, including six with no delay. The other 18 stayed on standard audio. None of the 54 changed routes early. A further 54 cases with interruptions or invalid conditions made no audio device changes. In six simulations the helper disappeared after the switch and the original route was restored.

The guard waits up to one second after the launch command finishes, within the existing 2.3-second launch budget. It requires the bundled helper to hold a read lock on the guard’s temporary lease after initializing its application object. The helper does not write to the file. The guard checks the pause and the output again before it switches. This change uses no extra audio buffer. The launch tests used a simulated application and real local locks. Hardware handoff and timing remain unverified.

**Bluetooth during startup.** On the test Mac we matched 1,088 historical Game Mode checks with Bluetooth packet reports within one millisecond. While the target was 60 ms, 88 of 134 checks showed more than 40% retransmissions. In those 88 checks 7,957 of 8,288 retries were marked NoSync. At the 30 ms target, the Mac counted 191 retries across 64,078 packets in 954 checks. These figures describe mixed Mac sessions. They do not measure lost notes or establish the cause of the retries.

The Mac also returned the same 7,680-frame device latency for all 914 queries in those windows, including 669 after a 30 ms radio report. At 48 kHz that property works out to 160 ms. Neither number establishes when sound reaches your ear. A faster key-to-ear result still needs a physical measurement.

**Build 37.8** changes the standard monitor only during an existing jump at 48 kHz and 512 samples. A timing correction can skip part of a sound even with zero short reads. The monitor checks whether a short attack is isolated by digital silence. If so, it can return that sound inside the current output block. Recovery may shift a previously skipped sound relative to its neighbors. The next block keeps the original read position. The shorter route, Game Mode observer and recording path are unchanged.

**What the timing data can tell us.** An earlier run of 22,489 output callbacks contained six corrections after startup. Two different simulated input schedules each reproduced all 48 saved queue depths and correction counts. The six corrections advanced the reader by at least 6,144 frames in total, or 128 ms spread across the run. The old monitor keeps a brief blend at each change. The 128 ms describes cumulative movement of the read position. These counters do not reveal which notes were affected, how long the sound took to arrive or what caused each jump.

**What we tested.** In each simulated schedule we placed six short stereo pulses in the skipped intervals. The standard callbacks in stable 0.3.6 and test build 37.7 lost all six. Build 37.8 returned all six at their original level. In a separate test, six pulses placed right at the new read position reached half amplitude after 59 samples on average in the older builds. The updated monitor reached that level on the first sample. The 1.23 ms difference applies only to that simulated fade. No sustained latency improvement was measured.

A separate marker sweep checked 19,072 channel and sample combinations around the six jumps in each schedule. A marker was one frame, with the first two positions after each old cursor excluded to avoid counting a sample previously used by interpolation. The new reader returned each of those 19,072 markers once at full amplitude. The normal reader lost 11,522 and attenuated 2,834. The markers were deliberately placed around corrections. This does not estimate how often notes go missing in a session.

We also varied relative callback timing by 0, 3, 5 and 10 percent over a short interval at 20 starting offsets. The 80 schedules used synthetic brief sounds surrounded by silence. The candidate changed 47 blocks. The same timing with continuous stereo or a very quiet tail left all 57,600 output blocks byte-identical to the control. Both Apple silicon and Rosetta ran the tests. In 5,000 synthetic corrections with 2,560 frames buffered, the 99th percentile processing time was 6.17 microseconds on Apple silicon and 10.21 microseconds under Rosetta. These times measure a software operation in isolation. The monitor can still skip material in a dense mix, when silence is too short or when a correction is too large.

**Why the queue is unchanged.** Two experiments removed early silence before the full correction occurred. Reversing the simulated clock shift led to 512 additional missing frames in the first experiment and 323 in a second test with a larger reserve. Both were rejected.

**Build 37.7** schedules the Game Mode request at the end of the existing 350 ms check. Before starting it verifies that the monitor has the selected output to itself. After a conflict it waits for fresh playback evidence, which may take a few seconds. An already engaged session can survive a temporary loss of the system signal. The observer stops reporting a positive signal immediately. If the signal remains absent for 800 ms it releases its request on the next check. Output loss, a handoff, loss of the monitor or loss of the helper lease can end the request earlier. The observer never launches a helper from a missing policy reading. Time spent in another game’s active mode does not count towards this app’s startup check. The previous behavior led to 14 false launches in 16 simulated brief signal gaps during another game. The change prevented all 14 in the replay.

**Upgrading.** A verified installation with a known earlier Game Mode observer asks for Set Up. The app checks the existing login item, signature, file contents and audio state before replacing that observer. It saves the previous file in the local Game Mode folder. A different or locally compiled observer may need a separate review. Off remains available on a recognized installation. The setup procedure uses the original Game Mode preferences and their saved values.

**Game Mode timing in simulation.** We compared the earlier 0.2.2 observer and the observer bundled in stable 0.3.6 with the observer first shipped in local build 37.7. With on-time simulated wakes the request moved from 500 ms after the first eligible playback report to 350 ms. Across four simulated wake delays the old times ranged from 500 to 610 ms and the new times ranged from 350 to 405 ms. Each architecture kept its existing request in 32 of 32 simulated 80 to 500 ms signal gaps and made no new request in eight short playback cases with a competing app. Both prior observers lost the request in those 32 interruptions and sent one during all eight competing cases. We have no evidence that these exact signal gaps occurred on a real Mac.

These are times to issue a request. Timing at the ear and Bluetooth latency after the connection settles are still unverified for this build. Build 37.7 kept the monitor from 37.6. Build 37.8 updates the monitor and keeps the 512-frame buffer.

**Build 37.6** also recognizes two short phrases while you edit. The monitor samples its existing sound timestamp and output progress on its control thread. It reports activity in tenths of a second when playback goes quiet. Both phrases must reach 1.4 seconds of activity, total at least three seconds and share one uninterrupted output session. The second must start within 8.5 seconds of the first observed quiet report, which typically follows about 2.3 seconds of silence. One verified quiet status update can bridge the edit. The app always requires fresh playback and a fresh quiet report before switching. Sparse notes can count for less than their full duration. A long musical rest can look like an edit.

**Simulated short phrases.** In each run we played two two-second phrases separated by 4.2 seconds. We varied the first callback delay from 0 to 600 ms, the number of Live engines, the report order and the panel polling time. Builds 37.3 and 37.5 entered the shorter route in 0 of 140 cases each. Build 37.6 entered it during the second pause in all 140. With 5.4, 7 and 10 seconds between phrases, 37.6 passed 28 of 28 cases per pause length. Two one-second bursts stayed on standard audio. All 400 negative cases left the route untouched. These counts apply separately to Apple silicon and Rosetta.

**What this changes.** More editing patterns can qualify for the shorter route. The audio callbacks, Game Mode helpers and 512-frame buffer stay the same. No further reduction in settled Bluetooth or key-to-ear delay has been measured. Simulated upgrades from 0.3.6, 37.3 and 37.5 refused busy playback and capture, retained the existing output at idle, and passed Off, On and restoration from backup. A real device test is still needed.

**Build 37.5** fixes a race in the automatic check. A new monitor can report zero output frames before its first callback. That first report can now mark the start of observation. The panel still requires a subsequent 512-frame stream with at least 400 blocks of progress and an uninterrupted quiet pause. If a heartbeat and the pause arrive between two polls, the monitor identifies the previous report as a routine playback update. Missing an unknown transition cancels the attempt. The monitor adds one flag to its existing local status file. The audio callbacks, Game Mode helpers and buffer size are unchanged from 37.4.

**Simulated route checks.** We compared the 37.3 code with 37.5 using the monitor and Game Mode status writers, the app’s automatic check and the route guard with simulated devices. On Apple silicon we varied playback length from 3 to 13 seconds in whole seconds, one or two Live engines, report order at startup and seven polling offsets. Each phrase was followed by a quiet edit. 37.3 switched in 232 of 308 runs. 37.5 switched and restored in all 308, and repeated that result under Rosetta. Each architecture also kept standard audio for 56 one- or two-second bursts and 308 simulated conflicts or invalid conditions. The 308 successful cases included simulated recording and output loss after the switch. These counts describe the selected timing cases. They cannot establish a typical success rate or key-to-ear latency on AirPods.

**Build 37.4** changes the start of standard playback only. After detecting a signal and checking the route, the monitor can register its output callback while the second input block arrives. It checks the route again before starting. The normal queue target stays at 1,024 frames. On a late first callback it can preserve a single 512-frame attack if the rest of the skipped region and a short guard interval are exact silence. Complex material can still lose part of its opening on a long Bluetooth wake. This has only been checked in simulation.

**Build 37.4 checks.** We compared the 0.3.6 normal monitor with the new one on the same simulated clock. We varied the delay before the output callback, the time the app spent registering that callback, the location of the first stereo impulse, subsequent sounds and the timing of the second input block. Each of the 51,760 scenarios ran on native Apple silicon and Rosetta.

- At zero registration cost, 1,792 of 2,576 isolated impulses changed amplitude or disappeared on the earlier monitor. The new one missed 224. These cases deliberately include unusually slow starts. The monitor keeps its usual behavior when the initial block is stale or the gap contains signal.
- Across all simulated costs, 12,320 cases returned the exact first impulse on both builds. It arrived earlier in 4,715 and at the same time in the rest. The largest advance was 10.8 ms under a simulated 10.7 ms registration cost. At zero cost there was no timing gain. No extra short reads were observed.
- These are simulated first-buffer results. They cannot establish typical startup speed, the registration time on a real Mac, ongoing Bluetooth delay or key-to-ear latency. A first note over a cold connection can still arrive late or lose its attack.

**Build 37.3** retains automatic operation and supports two Live processes from the same installation. Both must be output-only on the same virtual source and the app in front must be one of them. The guard checks both process IDs and Core Audio objects before switching. It waits for both on the selected AirPods and restores on a split, a new owner or a lost session. macOS can report only the underlying device. A session using BlackHole directly can look the same before a switch. It will fail verification if it stays behind. The route change can cause a gap.

**Build 37.2** removed the manual test. Standard monitoring still starts first. Once the monitor has shown sustained playback, a quiet edit in foreground Live can trigger one attempt. Selection of AirPods alone, a short burst or an already quiet app cannot trigger it. A foreground read and repeated checks of the same quiet report, selected output and current Game Mode owner precede a change. Calls, other audio, additional Live engines beyond the supported count or a recording at entry leave the standard route in place. The panel only checks the new status after the guard confirms the route and Game Mode.

The shorter path replaces BlackHole with the selected AirPods as the only member of Live AirPods. The monitor can no longer detect silence, so this path can hold AirPods and Game Mode during pauses. A handoff, incompatible audio, Off or Quit ends it. The app checks and restores the original device using its local receipt. A long rest can look like an editing pause. The transition can interrupt sound. Keep important work on stable 0.3.6.

**Build 37.3 checks.** In simulation, 37.2 allowed one Live engine and refused the same setup with two. On both Apple silicon and Rosetta the updated guard passed 15 refusal cases without writing, restored the original route when one engine stayed behind, and passed 40 paired cases covering both foreground choices, device order, recording and loss of a route or client. Stand-in processes exercised the executable check. An actual two-session switch, its timing and its effect on playback have yet to be verified on AirPods.

**Build 37.2 checks.** Simulated monitor sequences covered 1,000 pause timings. Simulated device tests checked the monitor leaving the old output, one physical route, competing clients, recording and recovery. Isolated native and Rosetta AppKit tests verified the status in both menus, quiet fallback, cancellation on Off, handoff and Quit, and explicit recovery after a failed restore. Automatic activation, performance during playing, iPhone round trips and screen recordings still require a real single-session trial.

## Latency tests

These hardware results come from the earlier manual build. We tested the installed 0.3.7 guard for 27 seconds on one Apple silicon Mac. Live’s audio engine was running with the transport stopped. Live was the only output client on the selected stereo AirPods. Game Mode engaged. The route returned to BlackHole, Game Mode switched off and the defaults, 48 kHz rate and 512-frame buffer were unchanged.

| Run | Bluetooth readings during the run | Time from first event to 30 ms |
| --- | --- | ---: |
| Normal monitoring, Live playing | 155 → 60 → 54 → 30 ms | 16.6 s |
| Early seven-second test, Live stopped | 161 → 60 ms | Never reached |
| 0.3.7 test, Live stopped | 165 → 60 → 58 → 30 ms | 22.2 s |

These are macOS Bluetooth reports. Both normal monitoring and the new route reached 30 ms. The runs used different material and durations. A 30 ms Bluetooth report does not measure total key-to-ear delay. Compare the same notes and passage at the same settings after each path settles. An acoustic timing reference is still required.

The regular software queue targets 1,024 frames at 48 kHz, about 21.3 ms. Skipping this stage does not guarantee an equal reduction in key-to-ear or playback delay. [Stable measurements and assumptions](https://github.com/tigobrata/Headphone-Relay/blob/main/RELEASE.md#latency-tests)

The optional Bluetooth check now watches for 45 seconds. In 11 archived Mac sessions with complete transitions from a 60 ms target to a confirmed 30 ms reading and back to the normal target, the first 30 ms reading took between 2.67 and 22.23 seconds. The median was 6.05 seconds. These were selected successes from mixed apps. They cannot establish how often a Live session reaches 30 ms or how quickly this build will get there.

### Why 30 ms is not the whole delay

For a warm output, a silent callback test on this Mac showed a 10.67 ms lead. In a separate session macOS reported 30 ms for Bluetooth. If the device delay fell by exactly the change in that Bluetooth reading, the estimated device delay would be 40 ms. A note that is ready to render can also wait up to one 512-sample block. Together, those assumptions give about **51–61 ms** on the shorter path. An extra block of processing would put the estimate at **61–72 ms**. Live, a MIDI controller, plug-ins, the instrument and the AirPods can all change the result. Physical key-to-ear and Space-to-ear times remain unmeasured.

We also simulated all 512 event positions against all 512 possible offsets between two regular audio callbacks. The queue test below places the signal 337 or 512 samples later at the two observed queue depths. Bypassing the relay can also catch the previous output callback in some alignments. With immediate processing on both routes, the modeled difference spanned 7.02–21.33 ms. If the shorter route needed one extra block to process a note, some alignments gave no improvement or were slower. This is a sensitivity test. We have no measurements of how often each alignment occurs.

### Checking native output

With Live stopped, play a continuous passage in a different app on the AirPods. Keep other Bluetooth audio devices idle. Compare **Force Game Mode** unchecked, checked for at least 30 seconds, then unchecked again. Keep the same app, device, volume and content. For this comparison, leave MSX and any other virtual output out of the path.

The optional local **Check Latency.command** inside the app under **Contents → Resources → Kit → Components → Optional → Live AirPods Game Mode** reads system Bluetooth timing events. It uses no microphone. A missing event means the result is unknown. A system Game Mode signal alone does not establish a lower delay. An acoustic test requires a shared physical reference.

## Handoff and queue tests

- On the test Mac we started a second, silent output client on the same AirPods. Within 0.21 seconds of that start the test had ended and the normal BlackHole route was back. Game Mode switched off. Output selection, rate and buffers stayed unchanged. This measured how long the app took to yield to another Mac client. The time it takes an iPhone to take over and return remains unmeasured.
- The [queue test](Kit/Components/Source/test_offset.c) placed an impulse in each of 512 positions on each stereo channel. With 849 or 1,024 frames available just before a read, the impulse appeared 337 or 512 samples later than a same-block pass through. At 48 kHz those offsets are **7.02 and 10.67 ms**. The first 512 frames of the reported depth include the block being read. The 512-frame control had zero offset. All 3,072 impulses arrived on the correct channel on native and Rosetta builds.
- These offsets isolate the software queue. Time between callbacks, Bluetooth, plug-ins and acoustic output are outside this test. Subtracting the whole 21.3 ms queue target from a playback estimate would overstate what we verified.

## Evidence and limits

- Native and Rosetta tests used a simulated audio graph. They covered device loss, changes during connection, headset mic use, competing apps, receipt checks, recovery and repeated supported capture transitions without a second output.
- Earlier isolated AppKit tests covered the Dock menu, cancellation, Off and On, handoff after restoration, child interruption and recovery. For 37.11 we exercised the request and its release in isolated processes, plus the menu action, messages and expiry checks without displaying the UI. A visual and hardware pass is still pending. Setup, login, Game Mode and removal tests used isolated fixtures.
- A clean local build and ad hoc signature checks passed. The 37.3 download kept the 0.3.6 monitor and Game Mode binaries. Build 37.4 updates the monitor and retains the same Game Mode components. The local toolchain used Zig CC and LLD. Apple’s build tools can produce different bytes.
- Actual phone switching, voice calls, automatic screen capture, output timing during sustained playing, heavy sessions, first launch after download and independent clean-machine testing remain open. No Apple notarization or independent security audit.

## Uninstaller checks

The uninstaller checks the installed edition against the files from the same download. Copies containing altered, extra or linked files were rejected in disposable directories. Simulated installation tests covered interrupted removal, busy outputs, repeated removal and preservation of backups. A real uninstall on a production Mac was not performed. Rebuild the companion for a locally built app with the following command.

    python3 -I -B Uninstaller/package.py "../RelayBuild/Headphone Relay.app" ../With-Uninstaller.zip

## Versions in this download

**0.3.7 · Experimental · build 37.17.** Click the version below the switch or choose About from the application menu or Settings. The visible version, channel and build come from the installed app’s metadata. This download includes a rebuilt uninstaller for this exact copy.

Use **0.3.7 experimental** for support requests. The app and its helpers have separate version numbers. The table lists the four bundles inside the listening app. The ZIP also includes **Uninstall Headphone Relay 0.3.7** as a separate application. The route guard is a signed executable inside the app.

| Component | Source file | Version | Build |
| --- | --- | --- | --- |
| App and menu bar | `panel.plist` | 0.3.7 | 37.17 |
| Audio monitor | `monitor.plist` | 0.3.7 | 37.17 |
| Optional banner filter | `banner.plist` | 0.3.0 | 31 |
| Game Mode session | `session.plist` | 0.3.7 | 37.9 |

Set Up checks the monitor version and build. This test uses monitor 0.3.7 build 37.17 and keeps the Game Mode helper from 37.9.

Run `python3 -I -B checks/release.py` from the repository root to compare the source, ZIP and release documentation.
