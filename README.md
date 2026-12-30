# Headphone Relay

Play Ableton Live through your AirPods with less Bluetooth delay. Both downloads include the app and matching uninstaller for **Apple silicon Macs (M1 or newer)**.

[**Download for macOS 15+ · 0.3.6 · Latest stable (ZIP)**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/main/Headphone-Relay-0.3.6-with-Uninstaller-macOS.zip) · build 36.1 · [Set up for Ableton Live](#set-up-once)

[**Download for macOS 14+ · 0.5.0 preview with Studio Reference (ZIP)**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-unified/Headphone-Relay-0.5.0-experimental-with-Uninstaller-macOS.zip) · build 50.9 · [Set up the preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#set-up-once)

**Testing on an M1 running Sonoma?** Setup passed in simulation. Please [let us know if playback and Game Mode work on your Mac](https://github.com/tigobrata/Headphone-Relay/issues/1).

[On/Off](#everyday-use) · [FAQ](FAQ.md) · [Uninstall](#uninstall) · [Version history](CHANGELOG.md)

## Everyday use

The Mac menu bar shows one Relay icon at a time. Clicking it opens the switch without changing playback.

### When Relay is on

Click the **headphones**. Use the green switch to turn Relay off.

<img src="docs/relay-on.png" width="302" alt="The headphones icon opens Headphone Relay with one green switch in the On position.">

### When Relay is off

Click the **muted speaker**. Use the gray switch to turn Relay back on.

<img src="docs/relay-off.png" width="302" alt="The muted speaker icon opens Headphone Relay with one gray switch in the Off position.">

If the icon is hidden, right-click Headphone Relay in the Dock for the same On/Off choice.

## Switch to your iPhone without reopening Live’s audio settings

Choose **Live AirPods** once in Ableton Live. When your AirPods switch to your iPhone, Live stays connected to that output. Its audio engine can keep running while the relay goes silent. Your session won’t suddenly play through the Mac speakers.

<details>
<summary>Still connected to the Mac? Release the AirPods for your iPhone</summary>

In Headphone Relay, click the gear and choose **Maintenance → Release for iPhone**. Then select the AirPods on your iPhone.

<img src="docs/release-for-iphone.png" width="302" alt="In 0.3.6, the Maintenance submenu contains Release for iPhone.">

If you decide to stay on the Mac, choose **Resume on Mac** in the same menu.

</details>

**To listen on your Mac again**, click the speaker icon at the top right of the menu bar and choose your AirPods. If the icon is hidden, choose your AirPods under [**Control Center → Sound**](https://support.apple.com/en-us/108786). Live audio returns through the AirPods without a trip to **Settings → Audio** to restart the engine or select the output again.

## Experimental builds

[**Try 0.5.0 for Mac · Unified preview with uninstaller**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-unified/Headphone-Relay-0.5.0-experimental-with-Uninstaller-macOS.zip) · [Setup and source](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified) · [Which setting should I use?](FAQ.md#which-setting-should-i-use)

**0.5.0 preview · build 50.9 · macOS 14+** — Choose AirPods in Mac Sound and turn Relay on. **Automatic** requests Game Mode across apps, even during pauses. You can try it without Ableton, BlackHole or microphone access.

**New in the preview** · [Studio Reference for AirPods Pro 2](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#studio-reference-in-live) adds optional EQ on the standard Live route. Compare **Hear Original** and **Hear Reference**, or play just the change with **Hear Difference**. Both comparison levels are about **4.6 dB quieter** to leave room for EQ peaks. Turn the volume down before switching Off or recording. You can [try a local audio file before installing](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#listen-before-installing).

**1. Open Settings.** Click the gear at the top right of the Headphone Relay window and choose [**Operating Mode**](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#settings).

<img src="docs/preview-settings.png" width="302" alt="The gear opens Settings. Operating Mode is highlighted above Set Up Ableton and Hide Game Mode banners in the 0.5.0 preview.">

**2. Choose a mode.** The checkmark shows the current choice. New installs start in **Automatic**.

<img src="docs/preview-modes.png" width="196" alt="The Operating Mode submenu shows a checkmark beside Automatic. The other choices are Ableton Only and Universal Only.">

For silent handoff and supported screen recordings in Live, choose [**Set Up Ableton**](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#optional-ableton-setup). Only this integration needs BlackHole 2ch. Automatic tries a shorter Live route when safe. The optional banner filter can dismiss Game Mode alerts across apps.

Use one version at a time. They share Mac-wide settings. Keep the uninstaller that came with your download. [Preview setup and upgrade notes](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#set-up-once)

<details>
<summary>Earlier experiments · 0.3.7 and 0.4.0</summary>

| Experiment | What it tests | Where to find it |
| --- | --- | --- |
| **0.3.7 · Lower latency** | Skipping the relay queue in Ableton Live while keeping the 512-sample buffer. End-to-end improvement is unverified. | [Experimental ZIP](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-lower-latency/Headphone-Relay-0.3.7-experimental-with-Uninstaller-macOS.zip) · [Test instructions](https://github.com/tigobrata/Headphone-Relay/tree/experimental-lower-latency) |
| **0.4.0 · Universal** | Using the relay in apps with an output selector. Logic Pro and FL Studio still need real playback tests. | [Experimental ZIP](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-universal/Headphone-Relay-Universal-0.4.0-experimental-with-Uninstaller-macOS.zip) · [Setup and source](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal) |

</details>

## How much faster was 0.3.6?

**About 171 ms before and 72 ms with Headphone Relay** once Game Mode settled. That’s roughly **100 ms less playback delay** on our test Mac.

| Ableton Live output | Estimated playback delay |
| --- | ---: |
| AirPods Pro directly | 171 ms |
| AirPods Pro through Headphone Relay with Game Mode settled | **72 ms** |

These are playback estimates. We didn’t time a physical keypress all the way to sound at the ear. We tested on an M4 Pro Mac with macOS 26.5, Live 12.1.11 under Rosetta, 48 kHz audio and a 512-sample buffer.

**How we got 72 ms.** On three playback starts, macOS reported Bluetooth delay falling from 150 ms through 60 ms to 30 ms. The relay added about 21 ms of buffering. Starting with Live’s direct-output estimate, that gives **171 + 21 − 120 ≈ 72 ms**. The first notes can take longer. Game Mode took several seconds to settle, and short plays can end before it does. [Test method and limits](RELEASE.md#latency-tests).

## Why not leave Game Mode on?

Keeping Game Mode on through pauses can help when you’re editing. It can also slow background tasks. In one short, plugged-in test we measured a **0.34 W** difference in average Mac power. The battery impact remains uncertain.

[See the workday estimates](FAQ.md#what-would-that-mean-over-a-workday) · [Read the FAQ](FAQ.md)

## Set up once

You’ll need an Apple silicon Mac with macOS 15 or later, AirPods and Ableton Live. Live can run natively or under Rosetta. Hardware testing so far is on macOS 26.5. The download runs without developer tools.

1. Unzip and move **Headphone Relay** to **Applications**. Keep **Uninstall Headphone Relay** for later. Install [BlackHole 2ch](https://existential.audio/blackhole/) separately and reserve it for Live. Keep your usual Mac input and output.
2. With playback stopped, open **Headphone Relay** from Applications and choose **Set Up**. Approve the Mac-wide Game Mode changes described below. If macOS asks for microphone access, **Live AirPods** needs it to read the BlackHole virtual input.
3. In **Live → Settings → Audio**, choose **Live AirPods (0 In, 2 Out)** as output. Set **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** as input.
4. Select your stereo AirPods in Mac Sound. Press Play at low volume. You can now close the window.

**First launch.** The stable download has an ad hoc signature and no Apple notarization. If macOS cannot verify the developer, review [Apple’s instructions](https://support.apple.com/en-us/102445). Only if you trust this copy, try opening it once, then use **System Settings → Privacy & Security → Open Anyway** if offered. Stop if macOS reports damage or malware. Leave Gatekeeper enabled.

<details>
<summary>Verify the ZIP</summary>

SHA-256 of the 0.3.6 download

```text
d319bded09e633f7afc9ea8c08b3b5072dd506baa44c41aac9c412e1edc036db
```

A matching digest confirms you have the same file. See [security notes](SECURITY.md) for what it can verify.

</details>

## One switch

Click Headphone Relay in the Dock to see the full window. Click the version below the switch or choose **About** to check your build.

<img src="docs/monitoring.png" width="268" alt="The stable 0.3.6 app window with Relay on, the switch below Ready for playback and the version at the bottom.">

**On** starts monitoring at login. Game Mode is requested when Live audio reaches the selected stereo AirPods. Connecting headphones alone won’t start it. The stream can stay warm for 30 seconds while you edit in Live. A headset call takes priority.

- **If the AirPods don’t switch automatically**, [select them on your iPhone](https://support.apple.com/en-us/104988). If they’re missing from the Mac’s Sound menu on your return, choose **Control Center → Bluetooth → your AirPods**.
- **Screen recording** — During supported macOS system recordings the relay tries to keep a single path to the AirPods so the recording gets one copy while you keep listening. A transition can briefly interrupt or overlap audio. Start recording before playback and check a short take. See [recording limits](Kit/Guide.txt).

**Off** stops monitoring and the relay’s Game Mode requests. Live stays silent on this output until you turn it on again. Closing the window keeps the menu bar and Dock controls available. They return at login. **Quit Headphone Relay** closes the controls and leaves your audio choice in place. Reopen the app from Applications to bring them back.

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

Game Mode depends on macOS behavior that Apple can change. Bluetooth still adds latency. The panel reports the system signal, which doesn’t measure delay at your ears. A route change can briefly interrupt playback. Some recorders hide their capture path, and the automatic transition has only been tested with simulated devices. Multiple Live instances sharing this output can mix.

Read the [setup and recovery guide](Kit/Guide.txt), [privacy notes](PRIVACY.md) and [test coverage](RELEASE.md).

## License

You may use, study, modify and share copies at no charge under the [Headphone Relay License](LICENSE). Paid studio work and selling music you create are fine. Selling Headphone Relay or modified copies, charging for access or including it in a paid bundle is prohibited. This is a source-available project.

Independent of Apple, Ableton and Existential Audio. See [component notices](NOTICES.md).
