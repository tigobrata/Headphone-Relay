# Privacy · Headphone Relay Universal 0.4.0 experimental · build 40.1

Automatic selection checks the app sending audio to the dedicated output. You can restrict it to one app in Settings. See [component versions](RELEASE.md#versions-in-this-download).

The audio monitor reads a dedicated BlackHole 2ch virtual input while the selected Headphone Relay output and AirPods are available. macOS calls this microphone access. The monitor opens no physical microphone. It checks which processes are using audio, device membership, sample rates and the frontmost app. Raw audio lives in memory and is never written to a recording by this app. Other apps using a shared virtual device can see its audio. Reserve BlackHole 2ch for Headphone Relay.

Automatic mode accepts a single identifiable app using the dedicated output. Core Audio may show multiple instances under the same bundle identifier. These instances can mix. The optional Source App restriction saves only the app’s bundle identifier in a private file named `source-app` in the monitor’s Application Support folder. Returning to Automatic or uninstalling clears this preference. An identifier is a routing hint and does not authenticate a publisher.

The app has no analytics, accounts, internet service, remote control server, code downloads or automatic updates. A user-selected link opens the BlackHole publisher’s website in the browser. The bundled developer timing script reads recent Bluetooth timing from the Mac’s local audio log. Keep diagnostic output private and share only redacted numbers.

## Setup and recording

- Game Mode asks for administrator approval to relax two Mac-wide game requirements for focus and full screen. Other games and system resource allocation can be affected. Reset Setup restores the saved values. Off preserves these settings. Apple may change this unsupported behavior.
- When macOS reports a supported recording, the monitor can temporarily replace BlackHole with the selected stereo AirPods in its own output device. A private receipt stores a digest of the device identifier for restoration. macOS can retain device membership until restored. The monitor removes the receipt when finished. It never captures the screen or saves a recording.

## Optional access

- Restoring the built-in mic after a matching idle AirPods reconnect changes the system input for every app. Turning the preference off stops further changes. Select your preferred input in System Settings.
- The optional banner filter uses broad Accessibility permission to examine notification UI around the helper’s own Game Mode transitions. The filter can miss an alert or dismiss another matching one. Notification text is not retained. Revoke the grant after removal. No Python permission is required for the app.

## Menu bar and Dock

The menu bar and Dock buttons use ordinary macOS controls. They need no Accessibility, screen recording or keyboard monitoring permission. When installed in Applications, setup adds a user login entry named local.headphonerelay.universal. It starts the controls without opening a window. They remain available with listening off. Reset Setup or uninstall removes that entry.

## Uninstaller

The companion checks the matching app in Applications, compares its files against a local manifest and checks whether the app is running. It invokes the bundled removal routine after confirmation. The main app moves to the Trash only after cleanup and another file check. No file list is uploaded.

## Local data

Per-user files are in the Headphone Relay Universal and Headphone Relay Universal Game Mode folders under Library/Application Support and matching local.hr-universal login entries under Library/LaunchAgents. A small list of helpers paused by the switch is stored under Library/Application Support/Headphone Relay Universal Switch. Timing counters, flags, locks and activity state use the macOS per-user temporary folder. No automatic upload occurs. Removing the app moves known components to a private temporary directory and preserves earlier update backups, unrecognized files and external drivers. Temporary files can persist until macOS cleans them up. macOS retains its own logs and permissions. Review saved versions before removing them.
