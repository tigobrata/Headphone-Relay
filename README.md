# Headphone Relay

Listen to Ableton Live through stereo AirPods on macOS. Leave the same output selected in Live when you switch between your Mac and phone. If the AirPods leave, the relay waits in silence and keeps your mix off the speakers.

<img src="docs/monitoring.png" width="356" alt="Headphone Relay showing Monitoring on, Ready for playback and one switch">

**0.3.1 · Source preview**
Build locally on Apple silicon. This project has no notarized download yet. Bluetooth still adds latency. For time-critical performance, check the timing with your own setup.

## Build

Start with a Mac running macOS 26, Apple Command Line Tools, and Python 3.11 or later. Use a standard account and a new destination folder. Read the [security notes](SECURITY.md) before running code or enabling experimental options.

From the repository root, run

    python3 -I -B build.py ../RelayBuild

The build runs local tests before producing `../RelayBuild/Headphone Relay.app`. It never installs a driver, starts the monitor, or requests administrator access. The scripts in the source tree are templates. Use the built app for setup. Do not disable macOS security checks.

## Set up once

1. Install [BlackHole 2ch](https://existential.audio/blackhole/) separately. Reserve it for Live. Leave your normal Mac inputs and outputs in place.
2. Open **Headphone Relay** and choose **Set Up**. Allow **Live AirPods** to read the BlackHole virtual input if macOS asks for microphone access.
3. In Live → Settings → Audio choose **Live AirPods (0 In, 2 Out)**, **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** for input.
4. Select your AirPods in Mac Sound and start at a low volume. Close the window whenever you like.

## One switch

**On** starts the relay at login. With your AirPods selected, it listens for Live playback. An open stream can stay warm for up to 30 seconds while you edit in Live. A headset call takes priority. To move to your phone, select your AirPods on the iPhone. Choose them in Mac Sound to return.

**Off** stops monitoring and pauses the optional helpers across logins. Live stays silent on this output. Switching back on restores the helpers that the switch paused. Closing the window keeps your choice.

The gear opens Settings. **Automation** includes an optional microphone preference and experimental Game Mode. Enabling Game Mode changes two Mac-wide preferences for games until you remove it. Switching monitoring off leaves those preferences intact. The optional banner filter requires Accessibility permission. All three are opt-in.

**Uninstall** is under Settings → Maintenance. First finish any recording and select another output in every Live window. The uninstaller keeps your sets, previous backups and BlackHole.

## Recording without an echo

All-system capture can pick up Live and the monitor together. Record Live alone if the recorder lets you select apps. Otherwise stop playback and recording, then choose **Settings → Recording → Prepare recording**. Start recording once the window shows **Recording mode**. This sends Live directly to your AirPods so you can keep listening. Stop both and choose **Finish recording** before switching devices. Try a short take first.

Read the [setup and recovery guide](Kit/Guide.txt), [privacy notes](PRIVACY.md) and [test coverage](RELEASE.md). Multiple Live sessions can mix on the same virtual output. Other apps using BlackHole can interfere. A missed callback or Bluetooth interruption can still cause a gap.

## License

You may use, study, modify and share copies at no charge under the [Headphone Relay License](LICENSE). Paid studio work and selling music you create are fine. Selling Headphone Relay or modified copies, charging for access or including it in a paid bundle is prohibited. This is a source-available project.

Independent of Apple, Ableton and Existential Audio. See [component notices](NOTICES.md).
