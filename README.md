# Headphone Relay 0.5.0 · Unified preview

[**Download the experimental Mac app and uninstaller**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-unified/Headphone-Relay-0.5.0-experimental-with-Uninstaller-macOS.zip) · [Setup](#set-up-once) · [FAQ](https://github.com/tigobrata/Headphone-Relay/blob/main/FAQ.md) · [Uninstall](#uninstall) · [Tests](RELEASE.md) · [Version history](CHANGELOG.md)

Choose your AirPods in Mac Sound. Turn on Headphone Relay once. It asks macOS for Game Mode across apps to reduce Bluetooth delay, even through pauses. Close the window and keep listening.

**Experimental · build 50.2.** [0.3.6 remains the latest stable download](https://github.com/tigobrata/Headphone-Relay/tree/main). This preview keeps the 37.17 audio engine. Choose **About** to check your build.

## Set up once

You’ll need AirPods and an Apple silicon Mac running macOS 15 or later. Hardware testing so far is on macOS 26.5.

1. Unzip the download. Drag **Headphone Relay** into **Applications**. Keep the matching uninstaller.
2. Select your stereo **AirPods** in Mac Sound. Open Headphone Relay and choose **Turn On**.
3. Review the one-time Game Mode approval. Choose **Done** and play audio as usual.

**That’s it for everyday listening.** No BlackHole, microphone access or Ableton installation is needed. You can optionally [hide Game Mode banners](#hide-game-mode-banners).

To open the switch, click the **headphones** or **muted speaker** in the menu bar. Click the switch on the right to turn Relay off or back on.

<img src="docs/menu-bar-switch.png" width="288" alt="The headphones icon opens the On switch. The muted speaker icon opens the Off switch.">

**What you’re approving** — Two Mac-wide settings let other games use Game Mode without focus or full screen, even while Relay is off. Game Mode can slow background work. **Settings → Maintenance → Reset Setup** restores the original values. [Battery estimates](https://github.com/tigobrata/Headphone-Relay/blob/main/FAQ.md#what-would-that-mean-over-a-workday)

**Upgrading?** Pause playback and recording. Quit the old app and replace it in Applications. Choose **Set Up** if prompted. Existing Live installations start in **Ableton Only** unless you had enabled Universal in build 50.1. Choose **Settings → Operating Mode → Automatic** for all apps and automatic shorter routing. If you’re coming from the [0.4.0 Universal experiment](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal), remove its separate virtual output using its own uninstaller first.

**First launch.** The experimental download has an ad hoc signature and no Apple notarization. If macOS cannot verify the developer, review [Apple’s instructions](https://support.apple.com/en-us/102445). Only if you trust this copy, try opening it once, then use **System Settings → Privacy & Security → Open Anyway** if offered. Stop if macOS reports damage or malware. Leave Gatekeeper enabled.

<details>
<summary>Verify the ZIP</summary>

SHA-256 of the 0.5.0 build 50.2 download

```text
df6a02138d45417692139a057525ea7ce3bb548957a6646499dbbdd9ef8d088f
```

A matching digest confirms you have the same file. See [security notes](SECURITY.md) for what it can verify.

</details>

## Which output do I select?

Keep the **actual AirPods** selected in Mac Sound. Firefox and other apps can use their normal Mac output. They may play through speakers if the AirPods leave the Mac.

### Optional Ableton setup

For silent iPhone handoff and supported screen recordings, add the dedicated **Live AirPods** output. Ableton Live can run natively or under Rosetta.

1. Install [BlackHole 2ch](https://existential.audio/blackhole/) and reserve it for Live. Keep your usual Mac input and output.
2. Pause playback and recording. With Relay on, open its gear menu and choose **Set Up Ableton**. If prompted, allow **Live AirPods** microphone access to read the BlackHole virtual input.
3. In **Live → Settings → Audio**, choose **Live AirPods (0 In, 2 Out)** as output, **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** as input. Start at low volume.

## Settings

Open the gear menu and choose **Operating Mode**. The checkmark shows your current mode. New installs start in **Automatic**.

<img src="docs/operating-mode-50.2.png" width="398" alt="Preview settings before Ableton setup. Operating Mode shows Automatic checked, Ableton Only and Universal Only. Set Up Ableton and Hide Game Mode banners appear in the gear menu.">

**Set Up Ableton** appears here until you add the dedicated Live output.

| Operating Mode | What happens when Relay is on |
| --- | --- |
| **Automatic** | The default for new installs. Requests Game Mode for eligible AirPods across apps, including through silence. If you added the Ableton output, Relay also tries a shorter path when it can switch safely during a quiet edit. |
| **Ableton Only** | Requests Game Mode for Live playback and editing. Keeps the standard Live route. Choosing this without the dedicated output offers to set it up. |
| **Universal Only** | Requests Game Mode across apps using normal AirPods audio. Pauses the dedicated Live output. Switch back to Automatic to hear Live on that output again. |

**Lower latency active** confirms the shorter path. **Standard audio** means regular monitoring continues. These are status messages. You never need to start a test. Neither a route change nor a Game Mode signal measures the delay at your ears. [Timing and tests](RELEASE.md#measurements)

## Hide Game Mode banners

Choose **Hide Banners** during setup, or **Settings → Hide Game Mode banners** later. Grant Accessibility access only to **Live Banner Filter**. If an older helper is installed or access is missing, choose **Set Up Banner Filter**. Reopen Settings after approval to see the checkmark.

The helper tries to dismiss Game Mode banners across all apps, including games, while Relay is on. A banner can flash or stay visible. Other notifications stay enabled. Use **Off** to stop the filter or remove it in Settings and revoke its Accessibility permission. [Privacy](PRIVACY.md)

## Switch to your iPhone without reopening Live’s audio settings

Choose **Live AirPods** once in Ableton Live. When your AirPods switch to your iPhone, Live stays connected to that output. Its audio engine can keep running while the relay goes silent. Your session won’t suddenly play through the Mac speakers.

**To listen on your Mac again**, click the speaker icon at the top right of the menu bar and choose your AirPods. If the icon is hidden, choose your AirPods under [**Control Center → Sound**](https://support.apple.com/en-us/108786). Playback returns on the standard route. Leave Live’s output alone. In Automatic, Relay checks for a shorter path again during a pause. Use **Settings → Release for iPhone** to release a busy connection.

## Normal monitoring

If the menu bar icon is hidden, right-click Headphone Relay in the Dock for the same On/Off choice.

**On** keeps your selected mode active across logins. The standard route can keep the stream active for up to 30 seconds while you edit in Live. A headset call takes priority.

- **If your AirPods are missing from Sound**, [reconnect them from Control Center → Bluetooth](https://support.apple.com/en-us/104988).
- **Screen recording with Live AirPods** — During supported macOS system recordings the relay tries to keep a single path to the AirPods so the recording gets one copy while you keep listening. A transition can briefly interrupt or overlap audio. Start recording before playback and check a short take. See [recording limits](Kit/Guide.txt).

**Off** stops Relay’s requests, audio monitor and banner filter. Live stays silent on the dedicated output until you turn it back on. Regular Mac audio keeps playing. The switch remembers your mode across logins.

Closing the window keeps the app running. **Quit Headphone Relay** releases the global request and restores standard routing. The standard Live monitor and an enabled banner filter can continue working. Use **Off** to stop everything.

## Uninstall

1. If you use Live AirPods, stop playback and recording and choose a different output in each Live window.
2. Quit **Headphone Relay** with Command-Q. Open **Uninstall Headphone Relay** from this download.
3. Confirm **Uninstall**. macOS may ask to restore the saved Game Mode preferences. The uninstaller removes the helpers and login items, checks any installed Live output and moves the matching app to the Trash. BlackHole, projects and backups stay in place.

If you use a different build, open its own **Settings → Maintenance → Uninstall Headphone Relay** before moving that app to the Trash. If you enabled the optional banner filter, remove its Accessibility permission in System Settings.

## Build from source (optional)

Use an Apple silicon Mac with Apple Command Line Tools and Python 3.11 or later. Read the [security notes](SECURITY.md). In a standard account, run this from the repository root with a new destination folder.

    python3 -I -B build.py ../RelayBuild

The build runs local tests and creates `../RelayBuild/Headphone Relay.app`. It never installs a driver, starts the monitor or requests administrator access. The source scripts are templates. Use the built app for setup and leave macOS security checks enabled.

## What to expect

Game Mode depends on macOS behavior that Apple can change. Bluetooth still adds latency. The panel reports the system signal, which doesn’t measure delay at your ears. A route change can briefly interrupt playback. Some recorders hide their capture path, and a silent hardware test cannot verify the sound during a live switch. Multiple Live instances sharing this output can mix.

Read the [setup and recovery guide](Kit/Guide.txt), [privacy notes](PRIVACY.md) and [test coverage](RELEASE.md).

## License

You may use, study, modify and share copies at no charge under the [Headphone Relay License](LICENSE). Paid studio work and selling music you create are fine. Selling Headphone Relay or modified copies, charging for access or including it in a paid bundle is prohibited. This is a source-available project.

Independent of Apple, Ableton and Existential Audio. See [component notices](NOTICES.md).
