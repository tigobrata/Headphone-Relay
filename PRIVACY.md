# Privacy · Headphone Relay 0.5.0 unified preview · build 50.9

**Studio Reference.** The player outside Applications opens only a file you select. It keeps up to 30 seconds of decoded stereo sound in memory. It does not write or upload audio. In the installed app, an optional session lock uses a temporary numeric value derived from the selected output UID to keep correction on one pair. This value lives only in macOS file locks. The temporary file is empty. No account or network is required.

For normal Mac playback, Automatic and Universal Only use the existing stereo AirPods connection. Setup installs the Game Mode helper and menu bar control. Neither BlackHole nor microphone permission is required for this. The helper can check selected audio devices and active output clients.

On Sonoma, the optional Ableton setup asks Core Audio for the size of its process list. This check reads no process names or audio and saves nothing.

With the optional Ableton output installed, the monitor uses the default output callback timing. Development tests of power and Bluetooth timing are separate from the installed app.

If another app starts playing, the route guard can check its output against the built-in speaker selected for Mac sound effects. It reads local device information and process activity. It never reads that app’s sound or saves those checks.

Before a change of route, the app checks whether its bundled Game Mode helper holds a temporary file lock. It checks the owning process locally. This adds no audio capture or persistent logs.

Opening the menu bar panel shows the current switch state. Changing the switch or operating mode can start or stop monitoring. See [component versions](RELEASE.md#versions-in-this-download).

The optional Ableton monitor reads a dedicated BlackHole 2ch virtual input while a compatible Live output and AirPods are available. macOS calls this microphone access. The monitor opens no physical microphone. It checks which processes are using audio, device membership, sample rates and the frontmost app. Raw audio lives in memory and is never written to a recording by this app. Other apps using a shared virtual device can see its audio. Reserve BlackHole 2ch for Live.

The app has no analytics, accounts, internet service, remote control server, code downloads or automatic updates. A user-selected link opens the BlackHole publisher’s website in the browser. The bundled developer timing script reads recent Bluetooth timing from the Mac’s local audio log. Keep diagnostic output private and share only redacted numbers.

## Automatic lower latency

In Automatic with Relay on and Live AirPods set up, the panel checks local monitor reports for a quiet pause after sustained playback. After a group of short sounds, the monitor can add a yes or no indication to its local status report. It saves no hit times or pitches. The same local report indicates whether the preceding update was a regular playback check and how much activity the monitor observed during a short phrase. It can also indicate when a clean playback interval followed an interruption at startup. This data contains no audio, notes or song names. A bundled helper checks the active audio clients, selected device, foreground process ID and the existing Game Mode request. For two Live engines it compares their running executable paths locally. It reads no Live project files or session logs. It can temporarily change the one device behind Live AirPods and request Game Mode. It uses a private, local recovery receipt with a digest of the selected device identifier. It opens no microphone and does not read or record audio. The shorter route ends on restoration, handoff, incompatible input or another app taking audio. A failed restoration can leave the receipt for recovery.

A private file in the Headphone Relay Switch support folder remembers the operating mode and whether the optional Live setup finished. It persists across restarts. Upgrades can read the prior Universal choice. Uninstall removes these settings. In Automatic and Universal Only, the panel holds a temporary file lock while requesting Game Mode. The watcher checks the lock owner and the playback devices in use. The file stays empty. This process does not record audio or store a list of clients. With Live AirPods enabled, the monitor can also report playback activity locally. After shared playback, the local monitor report may also include a number that marks continuous sound or a sequence of short sounds while Live has the AirPods to itself. No note names, pitches or audio are written to the report. A request can stay on through silence while the AirPods are selected.

When confirming Live playback, the observer checks whether another process is already playing on the selected AirPods. It uses Core Audio client and output identifiers. It does not record what anyone is listening to or keep a history of applications.

## Setup and recording

- Game Mode asks for administrator approval to relax two Mac-wide game requirements for focus and full screen. Other games and system resource allocation can be affected. Reset Setup restores the saved values. Off preserves these settings. Apple may change this unsupported behavior.
- When macOS reports a supported recording, the monitor can temporarily replace BlackHole with the selected stereo AirPods in its own output device. A private receipt stores a digest of the device identifier for restoration. macOS can retain device membership until restored. The monitor removes the receipt when finished. It never captures the screen or saves a recording.

## Optional access

- Restoring the built-in mic after a matching idle AirPods reconnect changes the system input for every app. Turning the preference off stops further changes. Select your preferred input in System Settings.
- Live Banner Filter is optional. It uses broad Accessibility access while Relay is on. It subscribes to window creation events from Notification Center and Game Mode changes. It may inspect visible banner structure and titles, including unrelated titles, to find a Game Mode alert. It checks matching descriptions and uses only Close. It never writes notification text to disk or transmits it. Choosing Set Up Banner Filter can replace an older verified helper. Turn the filter off in Settings and revoke access in System Settings to remove it.

## Menu bar and Dock

The menu bar and Dock buttons use ordinary macOS controls. They need no Accessibility, screen recording or keyboard monitoring permission. When installed in Applications, setup adds a user login entry named local.headphonerelay.panel. It starts the controls without opening a window. They remain available with listening off. Reset Setup or uninstall removes that entry.

## Uninstaller

The companion checks the matching app in Applications, compares its files against a local manifest and checks whether the app is running. It invokes the bundled removal routine after confirmation. The main app moves to the Trash only after cleanup and another file check. No file list is uploaded.

## Local data

Per-user files are in the Live AirPods and Live AirPods Game Mode folders under Library/Application Support and matching local.live-airpods login entries under Library/LaunchAgents. A small list of helpers paused by the switch is stored under Library/Application Support/Headphone Relay Switch. Timing counters, flags, locks and activity state use the macOS per-user temporary folder. No automatic upload occurs. Removing the app moves known components to a private temporary directory and preserves earlier update backups, unrecognized files and external drivers. Temporary files can persist until macOS cleans them up. macOS retains its own logs and permissions. Review saved versions before removing them.
