# Privacy · Headphone Relay 0.3.7 experimental for Ableton Live · build 37.3

Opening the menu bar panel shows the current switch state. Only changing the switch starts or stops monitoring. See [component versions](RELEASE.md#versions-in-this-download).

The audio monitor reads a dedicated BlackHole 2ch virtual input while a compatible Live output and AirPods are available. macOS calls this microphone access. The monitor opens no physical microphone. It checks which processes are using audio, device membership, sample rates and the frontmost app. Raw audio lives in memory and is never written to a recording by this app. Other apps using a shared virtual device can see its audio. Reserve BlackHole 2ch for Live.

The app has no analytics, accounts, internet service, remote control server, code downloads or automatic updates. A user-selected link opens the BlackHole publisher’s website in the browser. The bundled developer timing script reads recent Bluetooth timing from the Mac’s local audio log. Keep diagnostic output private and share only redacted numbers.

## Automatic lower latency

While On, the app checks local monitor reports for a quiet pause after sustained playback. A bundled helper checks the active audio clients, selected device, foreground process ID and the existing Game Mode request. For two Live engines it compares their running executable paths locally. It reads no Live project files or session logs. It can temporarily change the one device behind Live AirPods and request Game Mode. It uses a private, local recovery receipt with a digest of the selected device identifier. It opens no microphone and does not read or record audio. The shorter route ends on restoration, handoff, incompatible input or another app taking audio. A failed restoration can leave the receipt for recovery.

## Setup and recording

- Game Mode asks for administrator approval to relax two Mac-wide game requirements for focus and full screen. Other games and system resource allocation can be affected. Reset Setup restores the saved values. Off preserves these settings. Apple may change this unsupported behavior.
- When macOS reports a supported recording, the monitor can temporarily replace BlackHole with the selected stereo AirPods in its own output device. A private receipt stores a digest of the device identifier for restoration. macOS can retain device membership until restored. The monitor removes the receipt when finished. It never captures the screen or saves a recording.

## Optional access

- Restoring the built-in mic after a matching idle AirPods reconnect changes the system input for every app. Turning the preference off stops further changes. Select your preferred input in System Settings.
- The optional banner filter uses broad Accessibility permission to examine notification UI around the helper’s own Game Mode transitions. The filter can miss an alert or dismiss another matching one. Notification text is not retained. Revoke the grant after removal. No Python permission is required for the app.

## Menu bar and Dock

The menu bar and Dock buttons use ordinary macOS controls. They need no Accessibility, screen recording or keyboard monitoring permission. When installed in Applications, setup adds a user login entry named local.headphonerelay.panel. It starts the controls without opening a window. They remain available with listening off. Reset Setup or uninstall removes that entry.

## Uninstaller

The companion checks the matching app in Applications, compares its files against a local manifest and checks whether the app is running. It invokes the bundled removal routine after confirmation. The main app moves to the Trash only after cleanup and another file check. No file list is uploaded.

## Local data

Per-user files are in the Live AirPods and Live AirPods Game Mode folders under Library/Application Support and matching local.live-airpods login entries under Library/LaunchAgents. A small list of helpers paused by the switch is stored under Library/Application Support/Headphone Relay Switch. Timing counters, flags, locks and activity state use the macOS per-user temporary folder. No automatic upload occurs. Removing the app moves known components to a private temporary directory and preserves earlier update backups, unrecognized files and external drivers. Temporary files can persist until macOS cleans them up. macOS retains its own logs and permissions. Review saved versions before removing them.
