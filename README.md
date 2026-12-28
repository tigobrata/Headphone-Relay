# Headphone Relay

[**Download for Mac · 0.3.6 · Latest stable (ZIP)**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/main/Headphone-Relay-0.3.6-with-Uninstaller-macOS.zip) · [Set up](#set-up-once) · [Game Mode and battery life](#why-not-leave-game-mode-on) · [Uninstall](#uninstall) · [Version history](CHANGELOG.md)

Play Ableton Live through your AirPods with less Bluetooth delay. Headphone Relay asks macOS for Game Mode when Live plays through your AirPods.

**Use 0.3.6 for everyday Ableton sessions.** The ZIP includes the app and its matching uninstaller. The main download stays on the stable version until a new one is explicitly promoted.

## Switch to your iPhone without reopening Live’s audio settings

Choose **Live AirPods** once in Ableton Live. When your AirPods switch to your iPhone, Live stays connected to that output. Its audio engine can keep running while the relay goes silent. Your session won’t suddenly play through the Mac speakers.

**To listen on your Mac again**, click the speaker icon at the top right of the menu bar and choose your AirPods. If the icon is hidden, choose your AirPods under [**Control Center → Sound**](https://support.apple.com/en-us/108786). Live audio returns through the AirPods without a trip to **Settings → Audio** to restart the engine or select the output again.

## Experimental builds

| Experiment | What it tests | Where to find it |
| --- | --- | --- |
| **0.3.7 · Lower latency** | Skipping the relay queue in Ableton Live while keeping the 512-sample buffer. End-to-end improvement is unverified. | [Experimental ZIP](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-lower-latency/Headphone-Relay-0.3.7-experimental-with-Uninstaller-macOS.zip) · [Test instructions](https://github.com/tigobrata/Headphone-Relay/tree/experimental-lower-latency) |
| **0.4.0 · Universal** | Using the relay in apps with an output selector. Logic Pro and FL Studio still need real playback tests. | [Experimental ZIP](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-universal/Headphone-Relay-Universal-0.4.0-experimental-with-Uninstaller-macOS.zip) · [Setup and source](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal) |

Both experiments are separate from stable and from each other. A higher version number alone does not mean you should upgrade. Test one build at a time on a separate Mac. All three use BlackHole and the same Mac-wide Game Mode settings.

## Everyday use

**0.3.6 · Stable · build 36.1.** Click the version below the switch or choose **About** in the app menu or Settings to see the exact build.

**Click the menu bar icon to see Headphone Relay and its On/Off switch.** Opening the control leaves playback alone. Use the switch to change the sound. If the menu bar is full, right-click Headphone Relay in the Dock for the same choice. Click the Dock icon to open the full window.

<img src="docs/monitoring.png" width="356" alt="Headphone Relay with one switch turned on, ready for playback">

## How much faster was 0.3.6?

**About 171 ms before and 72 ms with Headphone Relay** once Game Mode settled. That’s roughly **100 ms less playback delay** on our test Mac.

| Ableton Live output | Estimated playback delay |
| --- | ---: |
| AirPods Pro directly | 171 ms |
| AirPods Pro through Headphone Relay with Game Mode settled | **72 ms** |

These are playback estimates. We didn’t time a physical keypress all the way to sound at the ear. We tested on an M4 Pro Mac with macOS 26.5, Live 12.1.11 under Rosetta, 48 kHz audio and a 512-sample buffer.

**How we got 72 ms.** On three playback starts, macOS reported Bluetooth delay falling from 150 ms through 60 ms to 30 ms. The relay added about 21 ms of buffering. Starting with Live’s direct-output estimate, that gives **171 + 21 − 120 ≈ 72 ms**. The first notes can take longer. Game Mode took several seconds to settle, and short plays can end before it does. [Test method and limits](RELEASE.md#latency-tests).

## Why not leave Game Mode on?

**During a session, keeping it on can help.** In three 10-second tests just after Game Mode switched on, we saw six gaps longer than 16 ms between audio callbacks. In three equally long tests with Game Mode already running, we saw none. We sent silence to measure timing, so we can’t say how many gaps you’d hear.

[Apple explains](https://support.apple.com/en-us/105118) that Game Mode reduces Bluetooth latency and gives games priority on the CPU and GPU. That can slow background work. Stable 0.3.6 requests Game Mode automatically during playback. To keep it on through long pauses, the [0.3.7 experiment](https://github.com/tigobrata/Headphone-Relay/tree/experimental-lower-latency#keep-game-mode-on-through-pauses) offers **Force Game Mode** with stereo AirPods selected.

**What about battery life?** Our M4 Pro Mac averaged **26.50 W off** and **26.84 W on** in a two-minute test. The Mac was plugged in, with AirPods Pro 2 selected and no audio playing. The difference averaged **+0.34 W**, but the Mac drew less power with Game Mode on in two of four comparisons. We couldn’t establish a consistent power cost.

If that 0.34 W difference held on battery, count only the hours when automatic mode would have switched off. For example, if it already runs for six hours of an eight-hour session, keeping it on adds **two hours**.

| Extra time on | Extra energy | 70 Wh battery | 100 Wh battery |
| ---: | ---: | ---: | ---: |
| 2 hours | 0.68 Wh | 1.0% | 0.7% |
| 4 hours | 1.36 Wh | 1.9% | 1.4% |
| 8 hours | 2.72 Wh | 3.9% | 2.7% |

These are illustrative shares of a full Mac battery. We didn’t measure battery drain during playback or AirPods battery life. [Test method and results](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#switching-and-pauses).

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
