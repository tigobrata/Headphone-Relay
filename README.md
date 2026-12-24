# Headphone Relay

**Lower-latency Ableton Live playback on AirPods. One switch.**

Press Play in Live with stereo AirPods selected on your Mac. Headphone Relay automatically asks macOS for Game Mode to reduce Bluetooth delay. Pause to edit, switch apps or move the AirPods to your phone. The relay follows the audio and keeps Live off the Mac speakers.

<img src="docs/monitoring.png" width="356" alt="Headphone Relay with one switch turned on, ready for playback">

**0.3.2 · Source preview for Apple silicon.** Live can run natively or under Rosetta. The app needs macOS 15 or later. Hardware testing so far is on macOS 26.5. There’s no Apple-notarized download yet.

## Set up once

1. [Build the app](#build) and install [BlackHole 2ch](https://existential.audio/blackhole/). Reserve BlackHole for Live. Keep your usual Mac input and output.
2. Open **Headphone Relay → Set Up** with playback stopped. Approve Game Mode and allow **Live AirPods** to read the BlackHole virtual input if macOS asks for microphone access.
3. In **Live → Settings → Audio**, select **Live AirPods (0 In, 2 Out)** as output. Use **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** for input.

Select your AirPods in Mac Sound and press Play at a low volume. You can close the window. There’s no separate Game Mode or recording switch.

## On or Off

**On** starts at login. Game Mode is requested when Live audio reaches the selected stereo AirPods. Connecting headphones alone won’t start it. The stream can stay warm for 30 seconds while you edit in Live. A headset call takes priority.

- **Switching devices** — Select the AirPods on your iPhone if they don’t switch automatically. The relay goes silent when they leave. Select them again in Mac Sound to return.
- **Screen recording** — For a supported macOS system recording, the relay switches Live to one direct AirPods path to avoid recording the same sound twice. You can keep listening. It switches back afterward. For important takes, start recording before playback and check a short sample. [Recording limits](Kit/Guide.txt) apply.

**Off** stops monitoring and the login helpers, including Game Mode requests. Live stays silent on this output until you turn it on again. Closing the window keeps your choice.

**What setup changes** — Administrator approval relaxes two Mac-wide Game Mode requirements. Other games can use Game Mode in the background or outside full screen, which can slow other apps. This persists through Off. **Settings → Maintenance → Reset Setup** restores the saved settings. **Uninstall Headphone Relay** also removes the device after you select another Live output.

## Build

Use an Apple silicon Mac with Apple Command Line Tools and Python 3.11 or later. Read the [security notes](SECURITY.md). In a standard account, run this from the repository root with a new destination folder.

    python3 -I -B build.py ../RelayBuild

The build runs local tests and creates `../RelayBuild/Headphone Relay.app`. It never installs a driver, starts the monitor or requests administrator access. The source scripts are templates. Use the built app for setup and leave macOS security checks enabled.

## What to expect

Game Mode depends on macOS behavior that Apple can change. Bluetooth still adds latency. The panel reports the system signal, which doesn’t measure delay at your ears. A route change can briefly interrupt playback. Some recorders hide their capture path, and the automatic transition has only been tested with simulated devices. Multiple Live instances sharing this output can mix.

Read the [setup and recovery guide](Kit/Guide.txt), [privacy notes](PRIVACY.md) and [test coverage](RELEASE.md).

## License

You may use, study, modify and share copies at no charge under the [Headphone Relay License](LICENSE). Paid studio work and selling music you create are fine. Selling Headphone Relay or modified copies, charging for access or including it in a paid bundle is prohibited. This is a source-available project.

Independent of Apple, Ableton and Existential Audio. See [component notices](NOTICES.md).
