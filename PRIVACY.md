# Headphone Relay privacy

The base audio monitor reads a dedicated BlackHole 2ch virtual input while a compatible Live output and AirPods are available. macOS calls this microphone access. The monitor opens no physical microphone. It checks which processes are using audio, device membership, sample rates and the frontmost app. Raw audio lives in memory and is never written to a recording by this app. Other apps using a shared virtual device can see its audio. Reserve BlackHole 2ch for Live.

The app has no analytics, accounts, internet service, remote control server, code downloads or automatic updates. A user-selected link opens the BlackHole publisher’s website in the browser. The bundled developer timing script reads recent Bluetooth timing from the Mac’s local audio log. Keep diagnostic output private and share only redacted numbers.

## Optional access

- Restoring the built-in mic after a matching idle AirPods reconnect changes the system input for every app. Turning the preference off stops further changes. Select your preferred input in System Settings.
- Game Mode asks for administrator approval to relax two Mac-wide game requirements for focus and full screen. Other games and system resource allocation can be affected. Original values are saved for Undo. Apple may change this unsupported behavior.
- The optional banner filter uses broad Accessibility permission to examine notification UI around the helper’s own Game Mode transitions. The filter can miss an alert or dismiss another matching one. Notification text is not retained. Revoke the grant after removal. No Python permission is required for the app.
- Recording mode temporarily changes only the relay’s device membership. An owner-only receipt binds the change to a digest of the selected output identifier. macOS can store that device configuration until it is restored. Finish recording removes the receipt. The app never captures the screen or saves a recording.

## Local data

Per-user files are in the Live AirPods and Live AirPods Game Mode folders under Library/Application Support and matching local.live-airpods login entries under Library/LaunchAgents. A small list of optional helpers paused by the switch is stored under Library/Application Support/Headphone Relay Switch. Timing counters, flags, locks and activity state use the macOS per-user temporary folder. No automatic upload occurs. Removing the app moves known components to a private temporary directory and preserves earlier update backups, unrecognized files and external drivers. Temporary files can persist until macOS cleans them up. macOS retains its own logs and permissions. Review saved versions before removing them.
