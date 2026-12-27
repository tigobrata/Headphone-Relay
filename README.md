# Headphone Relay

[**Download Headphone Relay for Mac · 0.3.6 beta (ZIP)**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/e7393e88c21c4f60af704a962a8184945a24a548/Headphone-Relay-0.3.6-macOS.zip)

Play Ableton Live through your AirPods with less Bluetooth delay. Headphone Relay asks macOS for Game Mode when Live plays through your AirPods. If they switch to your phone, Live waits silently. It won’t jump to the Mac speakers.

**Click the menu bar icon to see Headphone Relay and its On/Off switch.** Opening the control leaves playback alone. Use the switch to change the sound. If the menu bar is full, right-click Headphone Relay in the Dock for the same choice. Click the Dock icon to open the full window.

<img src="docs/monitoring.png" width="356" alt="Headphone Relay with one switch turned on, ready for playback">

## How much faster was it?

**macOS reported 150 ms of Bluetooth delay before playback and 30 ms once Game Mode settled.** That’s a 120 ms reduction (80%) in the Bluetooth part of the audio path on our test Mac.

| Bluetooth timing on the same pair of AirPods Pro | Delay reported by macOS |
| --- | ---: |
| Connected, before playback with Game Mode off | 150 ms |
| During the transition into Game Mode | 60 ms |
| Playing Live with Game Mode settled | **30 ms** |
| After Stop and release of Game Mode | 150 ms |

We saw the change on three playback starts. Reaching 30 ms took several seconds. A short play can end before that happens.

**The relay also buffers audio.** Early test builds queued 144–219 ms after the Bluetooth change. With the queue fix we observed **1,024 frames at 48 kHz, or 21.3 ms**. That is still the target with 512-sample blocks. The earlier queue figures were from prototypes, so they don’t describe ordinary direct AirPods playback.

We tested with Live 12.1.11 under Rosetta on an M4 Pro Mac running macOS 26.5. We read Bluetooth timing events and counted queued frames separately. We didn’t measure total key-to-ear latency. Live, instruments, plug-ins and output buffering all affect what you hear. [See the method and limits](RELEASE.md#latency-tests).

## Set up once

You’ll need an Apple silicon Mac with macOS 15 or later, AirPods and Ableton Live. Live can run natively or under Rosetta. Hardware testing so far is on macOS 26.5. The download runs without developer tools.

1. Unzip the download and drag **Headphone Relay** into **Applications**. Install [BlackHole 2ch](https://existential.audio/blackhole/) separately and reserve it for Live. Keep your usual Mac input and output.
2. With playback stopped, open **Headphone Relay** from Applications and choose **Set Up**. Approve the Mac-wide Game Mode changes described below. If macOS asks for microphone access, **Live AirPods** needs it to read the BlackHole virtual input.
3. In **Live → Settings → Audio**, choose **Live AirPods (0 In, 2 Out)** as output. Set **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** as input.
4. Select your stereo AirPods in Mac Sound. Press Play at low volume. You can now close the window.

**First launch.** This free beta has an ad hoc signature and no Apple notarization. If macOS cannot verify the developer, review [Apple’s instructions](https://support.apple.com/en-us/102445). Only if you trust this copy, try opening it once, then use **System Settings → Privacy & Security → Open Anyway** if offered. Stop if macOS reports damage or malware. Leave Gatekeeper enabled.

<details>
<summary>Verify the ZIP</summary>

SHA-256 of the 0.3.6 download

```text
db8605e24b6baa8af93b36627ed5aacb099fe0cf47c2bd9eb8c0f813f311ce25
```

A matching digest confirms you have the same file. See [security notes](SECURITY.md) for what it can verify.

</details>

## One switch

**On** starts monitoring at login. Game Mode is requested when Live audio reaches the selected stereo AirPods. Connecting headphones alone won’t start it. The stream can stay warm for 30 seconds while you edit in Live. A headset call takes priority.

- **Switching devices** — Select the AirPods on your iPhone if they don’t switch automatically. The relay goes silent when they leave. Select them again in Mac Sound to return.
- **Screen recording** — During supported macOS system recordings the relay tries to keep a single path to the AirPods so the recording gets one copy while you keep listening. A transition can briefly interrupt or overlap audio. Start recording before playback and check a short take. See [recording limits](Kit/Guide.txt).

**Off** stops monitoring and the relay’s Game Mode requests. Live stays silent on this output until you turn it on again. Closing the window keeps the menu bar and Dock controls available. They return at login. **Quit Headphone Relay** closes the controls and leaves your audio choice in place. Reopen the app from Applications to bring them back.

**What setup changes** — Administrator approval relaxes two Mac-wide Game Mode requirements. Other games can use Game Mode in the background or outside full screen, which can slow other apps. This persists through Off. **Settings → Maintenance → Reset Setup** restores the saved settings. **Uninstall Headphone Relay** also removes the device after you select another Live output.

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
