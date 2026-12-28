# Headphone Relay 0.5.0 · Unified preview

[**Download the experimental Mac app and uninstaller**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-unified/Headphone-Relay-0.5.0-experimental-with-Uninstaller-macOS.zip) · [Setup](#set-up-once) · [FAQ](https://github.com/tigobrata/Headphone-Relay/blob/main/FAQ.md) · [Uninstall](#uninstall) · [Tests](RELEASE.md) · [Version history](CHANGELOG.md)

One menu bar switch controls Headphone Relay. Click the headphones to see the switch. Open the app’s gear menu to choose how you listen.

**Experimental · build 50.1.** [0.3.6 remains the latest stable download](https://github.com/tigobrata/Headphone-Relay/tree/main). This preview keeps the 37.17 audio engine. Choose **About** to check your build.

## Which output do I select?

Choose **your AirPods in Mac Sound**. Choose **Live AirPods inside Ableton Live** if you want Live to keep its audio engine connected during iPhone handoff. Other apps can keep using their normal Mac output.

## Settings

| Setting | When to use it |
| --- | --- |
| **Ableton Live → Standard** | The default. Relay monitors Live playback and requests Game Mode when needed. It can stay warm while you edit. |
| **Ableton Live → Lower Latency** | Try skipping the relay queue. Play, then pause with Live in front so Relay can check the route. **Lower latency active** confirms the switch. **Standard audio** means the regular route is in use. |
| **Universal** | Keep Game Mode requested for eligible stereo AirPods across apps, even when Live is closed or silent. Combine it with either Live setting. Background work can slow down. [Battery estimates](https://github.com/tigobrata/Headphone-Relay/blob/main/FAQ.md#what-would-that-mean-over-a-workday) |
| **Hide Game Mode banners** | Let the optional helper dismiss matching Game Mode alerts across all apps, including games. This requires Accessibility permission. |

Universal and Lower Latency start off. Your choices survive Off and the next login. **Off** ends Relay’s requests. With Universal on, the panel needs to stay running, but you can close its window. Use **Release for iPhone** to pause the request and the dedicated Live output.

Universal does not change your output device. Apps on the normal Mac output can fall back to speakers. Silent handoff and recording protection apply only to the dedicated Live route. The system’s Game Mode signal cannot guarantee a particular Bluetooth delay. [How we tested it](RELEASE.md#measurements).

**Previous Universal preview** — 0.4.0 used a dedicated virtual output for one other app. This preview uses the normal AirPods connection for other apps. It doesn’t migrate that older virtual device. Use the matching uninstaller before switching from the [0.4.0 experiment](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal).

## Hide Game Mode banners

During setup you can opt in, or use **Settings → Hide Game Mode banners** later. Grant Accessibility access only to **Live Banner Filter**. If an older helper is installed or access is missing, choose **Set Up Banner Filter**. A checkmark requires this build’s helper to be running. Reopen Settings after approval.

The filter checks for Game Mode alerts while Relay is on. A banner can flash before dismissal or stay visible if macOS changes the wording or layout. Other notifications stay enabled. Use **Off** to stop the filter or remove it in Settings and revoke its Accessibility permission. [Privacy](PRIVACY.md)

## Set up once

**Upgrading?** Stop playback and recording. Quit the old panel before replacing the app. Open the new copy and choose **Set Up** if prompted. Check **About** for build 50.1. macOS can ask again for permission to read the BlackHole input.

You’ll need an Apple silicon Mac with macOS 15 or later, AirPods and BlackHole 2ch. Ableton Live is optional. It can run natively or under Rosetta. Hardware testing so far is on macOS 26.5. The download runs without developer tools.

1. Unzip and move **Headphone Relay** to **Applications**. Keep **Uninstall Headphone Relay** for later. Install [BlackHole 2ch](https://existential.audio/blackhole/) separately and reserve it for Live. Keep your usual Mac input and output.
2. With playback stopped, open **Headphone Relay** from Applications and choose **Set Up**. Approve the Mac-wide Game Mode changes described below. If macOS asks for microphone access, **Live AirPods** needs it to read the BlackHole virtual input.
3. **If you use Ableton**, in **Live → Settings → Audio**, choose **Live AirPods (0 In, 2 Out)** as output. Set **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** as input.
4. Select your stereo AirPods in Mac Sound. For all apps, turn on **Settings → Universal**. Start at low volume. You can close the window.

**First launch.** The experimental download has an ad hoc signature and no Apple notarization. If macOS cannot verify the developer, review [Apple’s instructions](https://support.apple.com/en-us/102445). Only if you trust this copy, try opening it once, then use **System Settings → Privacy & Security → Open Anyway** if offered. Stop if macOS reports damage or malware. Leave Gatekeeper enabled.

<details>
<summary>Verify the ZIP</summary>

SHA-256 of the 0.5.0 build 50.1 download

```text
3106338a72f47f3a750cf3826f2992cd2cae67f46874c13abbcf3ac86313c9fe
```

A matching digest confirms you have the same file. See [security notes](SECURITY.md) for what it can verify.

</details>

## Switch to your iPhone without reopening Live’s audio settings

Choose **Live AirPods** once in Ableton Live. When your AirPods switch to your iPhone, Live stays connected to that output. Its audio engine can keep running while the relay goes silent. Your session won’t suddenly play through the Mac speakers.

**To listen on your Mac again**, click the speaker icon at the top right of the menu bar and choose your AirPods. If the icon is hidden, choose your AirPods under [**Control Center → Sound**](https://support.apple.com/en-us/108786). Playback returns on the standard route. Leave Live’s output alone. If you chose Lower Latency, Relay checks again during a pause.

## Normal monitoring

Click the headphones in the menu bar and use the switch inside. Right-click the Dock icon for the same On/Off switch.

**On** starts monitoring at login. Game Mode is requested when Live audio reaches the selected stereo AirPods. With Universal off, connecting headphones alone won’t start it. The standard route can keep the stream active for up to 30 seconds while you edit in Live. A headset call takes priority.

- **If your AirPods are missing from Sound**, [reconnect them from Control Center → Bluetooth](https://support.apple.com/en-us/104988).
- **Screen recording** — During supported macOS system recordings the relay tries to keep a single path to the AirPods so the recording gets one copy while you keep listening. A transition can briefly interrupt or overlap audio. Start recording before playback and check a short take. See [recording limits](Kit/Guide.txt).

**Off** stops monitoring and the relay’s Game Mode requests. Live stays silent on this output until you turn it on again. Closing the window keeps the menu bar and Dock controls available. They return at login. **Quit Headphone Relay** ends Universal and restores standard routing. Normal automatic monitoring and an enabled banner filter can continue. To stop everything, choose **Off**. Reopen the app from Applications to bring them back.

**What setup changes** — Administrator approval relaxes two Mac-wide Game Mode requirements. Other games can use Game Mode in the background or outside full screen, which can slow other apps. This persists through Off. **Settings → Maintenance → Reset Setup** restores the saved settings. **Uninstall Headphone Relay** also removes the device after you select another Live output.

## Uninstall

1. Stop playback and recording. Choose a different output in every open Live instance.
2. Quit **Headphone Relay** with Command-Q. Open **Uninstall Headphone Relay** from this download.
3. Confirm **Uninstall**. macOS may ask to restore the saved Game Mode preferences. The uninstaller removes the helpers and login items, checks the dedicated output and moves the matching app to the Trash. BlackHole, projects and backups stay in place.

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
