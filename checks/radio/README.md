# Local transport research

These checks never address an earbud. They have no transport backend and are excluded from both app bundles. The sole timing change shipped in the 37.16 local preview is a process-specific Core Audio hint for the normal monitor. When the short route is in use, Live supplies that output directly and the monitor cannot move its deadline.

## Reproduce the controls

On macOS with a C11 compiler, build each test from this directory into disposable storage. Run test_phase, test_receiver and test_cadence without arguments. Keep assertions enabled. Each process exits on a failed check. The last two timing tools take synthetic numerical records on standard input.

- test_phase.c keeps the retired 37.16 timing experiment here for offline regression tests only. It checks device identity, owner scope, a denied reset, an unreadable change and the following open. It substitutes the property backend.
- test_receiver.c drives the target and recovery policy. An isolated child ending or dying closes its private pipe. Only the memory provider treats that as a cancelled override. A real provider would need its own enforced expiry, connection identity, owner identity and fresh acknowledgements. A guessed delay, feature bit or Bluetooth connection is insufficient. Neither an unacknowledged request nor a missing release acknowledgement counts as success.
- test_cadence.c feeds 512-frame source blocks to a model using 480-frame packets at 48 kHz. A 15 ms target, 100 microseconds of processing per packet and a 7 ms delivery allowance are assumptions. The drift and packet boundaries are synthetic. A missed deadline discards the proposed schedule.
- test_local_sender.c consumes pairs of relative output and callback times in microseconds, beginning at output time zero. Use no arguments for the ordinary wait, strict for the tighter timer and strict stall to inject a 5 ms stall. It runs the schedule against the Mac clock in memory. Exit 3 means the policy fell back before the requested sequence ended. Neither the simulation nor its feedback comes from Bluetooth.
- queue_compare.c replays sorted input and output times in microseconds against the same ring used by stable 0.3.6. Supply the two counts, all input times, then all output times. Give the reader two full input blocks by its first pull. It prints each synthetic source position. This evaluates the schedule from a matched fresh start. The real queue can have a different history.

## Evidence required before changing wireless behavior

This Mac showed native requests for 30, 60 and 150 ms in the observed path. A 15 ms proposal requires a supported connection-scoped override on the existing Apple session. Verify immediate revocation on loss of owner or device before enabling it. Check physical sound against stable and the current shorter route with the same microphone, calibration, note timing, volume and 512-frame setup. A smaller receiver buffer is only part of the end-to-end delay.
