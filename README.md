# Headphone Relay 0.5.0 · Unified preview

[**Download Headphone Relay and Uninstall Headphone Relay (ZIP)**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-unified/Headphone-Relay-0.5.0-experimental-with-Uninstaller-macOS.zip)

**Experimental · build 50.9 · Apple silicon · macOS 14+** · [Latest stable for Ableton (0.3.6)](https://github.com/tigobrata/Headphone-Relay/tree/main) · [Changes](CHANGELOG.md)

Turn Relay on for lower Bluetooth latency across Mac apps. For Ableton Live, you can also keep one output during iPhone handoff and compare your mix through **Studio Reference** on AirPods Pro 2. This download is ad hoc signed and hasn’t been notarized by Apple.

[Install](#set-up-once) · [Set up Live](#optional-ableton-setup) · [Try Studio Reference](#studio-reference-in-live) · [FAQ](https://github.com/tigobrata/Headphone-Relay/blob/main/FAQ.md)

## Listen before installing

Optional. Open the unzipped app **outside Applications** to try Studio Reference without installing anything. Select AirPods Pro 2 in Mac Sound, enable Noise Cancellation and turn off Spatial Audio and other EQ. Start quiet. Choose a stereo WAV or AIFF, press Play and compare up to 30 seconds from the middle. Quit the player before installing. The player leaves Game Mode alone.

## Set up once

You’ll need AirPods and an **Apple silicon Mac (M1 or newer) running macOS Sonoma 14 or later**. The app and uninstaller now target Sonoma. We tested the setup steps with simulated Sonoma versions on macOS 26.5. We still need [confirmation on a real M1 running Sonoma](https://github.com/tigobrata/Headphone-Relay/issues/1).

1. Unzip the download. Drag **Headphone Relay** into **Applications**. Keep the matching uninstaller.
2. Select your stereo **AirPods** in Mac Sound. Open Headphone Relay and choose **Turn On**.
3. Review the one-time Game Mode approval. Choose **Done** and play audio as usual.

**That’s it for everyday listening.** No BlackHole, microphone access or Ableton installation is needed. You can optionally [hide Game Mode banners](#hide-game-mode-banners).

**What you’re approving** — Two Mac-wide settings let other games use Game Mode without focus or full screen, even while Relay is off. Game Mode can slow background work. **Settings → Maintenance → Reset Setup** restores the original values. [Battery estimates](https://github.com/tigobrata/Headphone-Relay/blob/main/FAQ.md#what-would-that-mean-over-a-workday)

**Upgrading?** Pause playback and recording. Quit the old app and replace it in Applications. Choose **Set Up** if prompted. Upgrades from build 50.2 or newer keep the saved mode. Older Live installations start in **Ableton Only** unless you enabled Universal in build 50.1. Choose **Settings → Operating Mode → Automatic** for all apps and automatic shorter routing. If you’re coming from the [0.4.0 Universal experiment](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal), remove its separate virtual output using its own uninstaller first.

**First launch.** The experimental download has an ad hoc signature and no Apple notarization. If macOS cannot verify the developer, review [Apple’s instructions](https://support.apple.com/en-us/102445). Only if you trust this copy, try opening it once, then use **System Settings → Privacy & Security → Open Anyway** if offered. Stop if macOS reports damage or malware. Leave Gatekeeper enabled.

<details>
<summary>Verify the ZIP</summary>

SHA-256 of the preview ZIP · build 50.9

```text
8bac2b6ea1876437eca02d13bb5c9c83651dd1469907da0aa102976732340e18
```

A matching digest confirms you have the same file. See [security notes](SECURITY.md) for what it can verify.

</details>

## Everyday use

The Mac menu bar shows one Relay icon at a time. Clicking it opens the switch without changing playback.

### When Relay is on

Click the **headphones**. Use the green switch to turn Relay off.

<img src="docs/relay-on.png" width="302" alt="The headphones icon opens Headphone Relay with one green switch in the On position.">

### When Relay is off

Click the **muted speaker**. Use the gray switch to turn Relay back on.

<img src="docs/relay-off.png" width="302" alt="The muted speaker icon opens Headphone Relay with one gray switch in the Off position.">

If the icon is hidden, right-click Headphone Relay in the Dock for the same On/Off choice.

## Which output do I select?

Keep the **actual AirPods** selected in Mac Sound. Firefox and other apps can use their normal Mac output. They may play through speakers if the AirPods leave the Mac.

### Optional Ableton setup

For silent iPhone handoff and supported screen recordings, add the dedicated **Live AirPods** output. Ableton Live can run natively or under Rosetta.

1. Install [BlackHole 2ch](https://existential.audio/blackhole/) and reserve it for Live. Keep your usual Mac input and output.
2. Pause playback and recording. With Relay on, open its gear menu and choose **Set Up Ableton**. If prompted, allow **Live AirPods** microphone access to read the BlackHole virtual input.
3. In **Live → Settings → Audio**, choose **Live AirPods (0 In, 2 Out)** as output, **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** as input. Start at low volume.

On Sonoma, Relay first checks whether Core Audio can identify which apps are using the output. If that check fails, it leaves your audio devices alone. Keep listening through the AirPods in Mac Sound and retry after updating macOS.

## Studio Reference in Live

This optional six-band EQ is an estimate for **AirPods Pro 2 with Noise Cancellation**. It affects the Live AirPods monitor for this session. Regular Mac audio and your Live set stay unchanged. Turn off Spatial Audio and other EQ first.

1. Complete [Ableton setup](#optional-ableton-setup). Turn Relay on in **Automatic** or **Ableton Only**.
2. Choose **Settings → Studio Reference → AirPods Pro 2**. If prompted, choose **Switch to Standard Audio**. The shortest route skips EQ. Standard audio keeps Game Mode available and can add latency.
3. In the main window, click **Hear Original** or **Hear Reference** to switch sides. The button names what you’ll hear next. **Hear Difference** below it plays Original minus Reference, including phase changes. **End Difference** brings back the side you chose.

**Why is it quieter?** Both sides play about **4.6 dB lower** than Off to leave room for EQ peaks. The exact change depends on your mix. The gain is fixed, with no compression, limiter or extra buffer. Use Hear Original for a fair comparison.

**Turn the volume down before leaving comparison.** Choosing **Studio Reference → Off**, quitting or starting a supported recording can bring the full level back. Off also lets Automatic try the shortest route again. Check your recording source before an important take.

The profile does not measure your ears. Check bass and bright detail on another system before a final master. [Measurements and limits](RELEASE.md#measurements) · [Profile sources](NOTICES.md#studio-reference)

## Settings

**1. Open Settings.** Click the gear at the top right of the Headphone Relay window and choose **Operating Mode**.

<img src="docs/preview-settings.png" width="302" alt="The gear opens Settings. Operating Mode is highlighted above Set Up Ableton and Hide Game Mode banners in the 0.5.0 preview.">

The gear menu also shows [**Set Up Ableton**](#optional-ableton-setup) until you add the Live output.

**2. Choose a mode.** The checkmark shows the current choice. New installs start in **Automatic**.

<img src="docs/preview-modes.png" width="196" alt="The Operating Mode submenu shows a checkmark beside Automatic. The other choices are Ableton Only and Universal Only.">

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

<details>
<summary>Still connected to the Mac? Release the AirPods for your iPhone</summary>

With **Live AirPods** set up in **Automatic** or **Ableton Only**, click the gear in Headphone Relay and choose **Release for iPhone**. Then select the AirPods on your iPhone.

<img src="docs/release-for-iphone.png" width="229" alt="In the 0.5.0 preview with the Live output active, the gear menu contains Release for iPhone.">

If you decide to stay on the Mac, choose **Resume on Mac** in the same menu.

</details>

**To listen on your Mac again**, click the speaker icon at the top right of the menu bar and choose your AirPods. If the icon is hidden, choose your AirPods under [**Control Center → Sound**](https://support.apple.com/en-us/108786). Playback returns on the standard route. Leave Live’s output alone. In Automatic, Relay checks for a shorter path again during a pause.

## Normal monitoring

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
