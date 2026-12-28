# Headphone Relay 0.3.7 · Experimental lower latency

[**Download the Mac app and uninstaller · 37.17**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-lower-latency/Headphone-Relay-0.3.7-experimental-with-Uninstaller-macOS.zip) · [Prior experimental download · 37.3](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/e81fe1ad5c898100f17decc611ed864295080dac/Headphone-Relay-0.3.7-experimental-with-Uninstaller-macOS.zip) · [Latest stable · 0.3.6](https://github.com/tigobrata/Headphone-Relay/tree/main) · [Version history](CHANGELOG.md) · [Uninstall](#uninstall)

Choose **Live AirPods** once in Ableton Live. Headphone Relay requests Game Mode when you play and tries a shorter audio path during a quiet edit. Use the headphones in the menu bar to turn it on or off. See [keeping Game Mode on through pauses](#keep-game-mode-on-through-pauses), [optional banner filtering](#quiet-game-mode-banners) and [test results](RELEASE.md#switching-and-pauses).

This is an experimental download for Apple silicon Macs. For regular sessions use [stable 0.3.6](https://github.com/tigobrata/Headphone-Relay/tree/main). The [Universal experiment](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal) tests other apps separately.

Keep only one version installed at a time. This preview uses the same app name, login items, output and Game Mode settings as 0.3.6. It can replace an existing copy. Keep the matching uninstaller from each ZIP.

**0.3.7 · Experimental · build 37.17.** Click the version below the switch or choose **About** in the app menu or Settings to see the exact build.

<img src="docs/monitoring.png" width="356" alt="Headphone Relay 0.3.7 showing the Experimental label underneath the switch">

## Set up once

**Upgrading?** Stop playback and recording. Quit the old panel before replacing the app. Open the new copy and choose **Set Up** if prompted. Check **About** for build 37.17. macOS can ask again for permission to read the BlackHole input.

You’ll need an Apple silicon Mac with macOS 15 or later, AirPods and Ableton Live. Live can run natively or under Rosetta. Hardware testing so far is on macOS 26.5. The download runs without developer tools.

1. Unzip and move **Headphone Relay** to **Applications**. Keep **Uninstall Headphone Relay** for later. Install [BlackHole 2ch](https://existential.audio/blackhole/) separately and reserve it for Live. Keep your usual Mac input and output.
2. With playback stopped, open **Headphone Relay** from Applications and choose **Set Up**. Approve the Mac-wide Game Mode changes described below. If macOS asks for microphone access, **Live AirPods** needs it to read the BlackHole virtual input.
3. In **Live → Settings → Audio**, choose **Live AirPods (0 In, 2 Out)** as output. Set **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** as input.
4. Select your stereo AirPods in Mac Sound. Press Play at low volume. You can now close the window.

**First launch.** The experimental download has an ad hoc signature and no Apple notarization. If macOS cannot verify the developer, review [Apple’s instructions](https://support.apple.com/en-us/102445). Only if you trust this copy, try opening it once, then use **System Settings → Privacy & Security → Open Anyway** if offered. Stop if macOS reports damage or malware. Leave Gatekeeper enabled.

<details>
<summary>Verify the ZIP</summary>

SHA-256 of the 0.3.7 build 37.17 download

```text
f5f89547c8c51bbd9985c75e721e805fff1c1f0adddba081172272bc66425213
```

A matching digest confirms you have the same file. See [security notes](SECURITY.md) for what it can verify.

</details>

## Turn it on and play

**On** starts standard monitoring with automatic Game Mode. Keep the app running. You can close its window. After sustained playback, the app looks for a quiet pause while you edit in Live. If the route is safe, it connects Live AirPods straight to your selected AirPods for the next notes. There is no separate command.

Right-click the Dock icon or open Settings to see the current route.

- **Standard audio** uses the regular relay. It can already have Game Mode on.
- **✓ Lower latency** means the shorter route and Game Mode are both active. The checkmark only appears after verification. A Game Mode banner alone cannot confirm which route is active.

Leave **Live AirPods** selected in Live. You can keep two sessions from the same Live installation open. The first passage plays through standard audio. A sustained phrase or two groups of four short hits can qualify. After sustained playback, a few quiet seconds with either session in front give the app time to try the shorter path. Active Live inputs, other audio or a recording prevent the switch. With two sessions the checkmark waits until both reach the same AirPods. If they split, the app attempts to restore standard audio. If any check fails, the app quietly stays on standard audio. It can try again after new playback. The app detects quiet audio, so a long musical rest can also qualify. Switching can briefly interrupt the next sound.

**Handoff and recording.** The short path can keep your AirPods and Game Mode active through pauses. Select your AirPods on the phone or choose **Release for iPhone** to hand off. A supported system recording can continue on a verified single path. Other input, another app using the AirPods or losing the selected output can end the short path. Keep BlackHole installed for standard playback and recovery.

Both routes have reached **30 ms on Bluetooth**. We have yet to measure the difference from a key strike to sound. See [measurements and limits](RELEASE.md#latency-tests). For normal monitoring only, use [stable 0.3.6](https://github.com/tigobrata/Headphone-Relay/tree/main). If a restore fails, stop playback and use **Restore** in the app.

## Keep Game Mode on through pauses

**✓ Lower latency\*** already keeps the output and Game Mode active through pauses. The initial switch still needs quiet. If you resume at the instant macOS changes devices, you may hear a gap. Tests with an active output found a shorter interruption than starting from cold. [Read the measurements](RELEASE.md#switching-and-pauses).

**Force Game Mode\*** lets you start the request before the first note. Select stereo AirPods in Mac Sound, turn Relay on and check **Force Game Mode** in Settings or the Dock menu. This also works for other apps that play straight to your AirPods. The checkmark shows your choice. The status shows the system signal. The wireless connection may still need time to settle.

\* Game Mode stays requested through silence. [Apple explains](https://support.apple.com/en-us/105118) that games receive CPU and GPU priority, so background work can slow down. Battery impact depends on workload. Uncheck Force Game Mode to return to automatic behavior. **Off**, **Release for iPhone** or quitting the panel clears the manual choice. Automatic operation is the default after login.

Force Game Mode alone never starts a silent audio stream, reroutes an app or pulls AirPods back from your phone. The request waits for an eligible output if the headphones leave. Apps playing directly to AirPods can switch to speakers on disconnect. The relay’s handoff and recording protection apply to the dedicated Live AirPods output.

## Quiet Game Mode banners

**Settings → Preferences → Filter Game Mode banners** is optional. While Relay is on, Live Banner Filter tries to dismiss Game Mode alerts **for every app, including games**. It uses broad Accessibility permission. Only grant it to Live Banner Filter. A banner can briefly flash or remain visible, especially with an unfamiliar title or language. Other notifications stay enabled.

**Off** stops the filter. To remove it, uncheck the preference and revoke its Accessibility permission in System Settings. If an older filter is already installed, remove it and enable it again to opt into the new behavior. Audio works without this permission.

## Switch to your iPhone without reopening Live’s audio settings

Choose **Live AirPods** once in Ableton Live. When your AirPods switch to your iPhone, Live stays connected to that output. Its audio engine can keep running while the relay goes silent. Your session won’t suddenly play through the Mac speakers.

**To listen on your Mac again**, click the speaker icon at the top right of the menu bar and choose your AirPods. If the icon is hidden, choose your AirPods under [**Control Center → Sound**](https://support.apple.com/en-us/108786). Playback returns on the standard route. You can leave Live’s output alone while the relay checks whether it can switch to the shorter path again.

## Normal monitoring

Click the headphones in the menu bar and use the switch inside. Right-click the Dock icon for the same On/Off switch.

**On** starts monitoring at login. Game Mode is requested when Live audio reaches the selected stereo AirPods. In automatic mode connecting headphones alone won’t start it. The standard route can keep the stream active for up to 30 seconds while you edit in Live. A headset call takes priority.

- **If your AirPods are missing from Sound**, [reconnect them from Control Center → Bluetooth](https://support.apple.com/en-us/104988).
- **Screen recording** — During supported macOS system recordings the relay tries to keep a single path to the AirPods so the recording gets one copy while you keep listening. A transition can briefly interrupt or overlap audio. Start recording before playback and check a short take. See [recording limits](Kit/Guide.txt).

**Off** stops monitoring and the relay’s Game Mode requests. Live stays silent on this output until you turn it on again. Closing the window keeps the menu bar and Dock controls available. They return at login. **Quit Headphone Relay** restores standard routing, closes the controls and leaves your normal monitoring choice in place. Reopen the app from Applications to bring them back.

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
