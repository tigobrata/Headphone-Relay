# Headphone Relay 0.3.7 · Experimental lower latency

[**Download the experimental Mac ZIP**](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-lower-latency/Headphone-Relay-0.3.7-experimental-with-Uninstaller-macOS.zip) · [Latest stable · 0.3.6](https://github.com/tigobrata/Headphone-Relay/tree/main) · [Version history](CHANGELOG.md) · [Uninstall](#uninstall)

**For testing only.** Stay on 0.3.6 for regular Ableton sessions. This is the same Headphone Relay app with a temporary test available in its Dock menu and Settings. It opens in normal monitoring. The [Universal experiment](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal) tests other apps separately.

Use a separate test Mac with only one build installed. This preview uses the same app name, login items, output and Game Mode settings as 0.3.6. It can replace an existing copy. Keep the matching uninstaller from each ZIP.

**0.3.7 · Experimental · build 37.1.** Click the version below the switch or choose **About** in the app menu or Settings to see the exact build.

<img src="docs/monitoring.png" width="356" alt="Headphone Relay 0.3.7 showing the Experimental label underneath the switch">

## Compare the two paths

1. [Set up once](#set-up-once). Listen through normal monitoring in Live first.
2. Pause Live and all other audio, including browsers. Stop calls and recordings. Keep one Live audio engine open with **No Device** for input. Leave stereo AirPods selected in Mac Sound.
3. Right-click **Headphone Relay** in the Dock and choose **Test Lower Latency**. Wait for **Play in Live**. Play the same passage and try the same live notes for at least 30 seconds. Keep Live at 48 kHz and 512 samples.
4. Stop playback. Choose **End Latency Test** in the same menu to restore normal monitoring. **Off** ends the test and stops monitoring. **Quit** ends the test and leaves your regular monitoring preference intact.

The first switch can take a moment. Changing the route during playback can interrupt it. If the test is interrupted, stop playback and recording. If the app shows **Restore audio**, use **Restore** before trying again. [Recovery guide](Kit/Guide.txt)

## What changes during the test?

- **Latency** — Live sends audio to the AirPods through its existing output, skipping the normal queue. The regular queue target is about 21 ms. Both paths reached 30 ms on the Bluetooth portion in separate runs. Actual savings and key-to-ear latency remain unmeasured. Game Mode and Bluetooth still take time to settle.
- **BlackHole 2ch** — Keep it installed. It supports playback detection, normal monitoring, silence when the AirPods are away and restoration after the test.
- **Pauses and iPhone** — The test can keep the AirPods and Game Mode active through pauses. Use **Settings → Release for iPhone** or select the AirPods on the phone. Losing the AirPods, mic activity or another audio app can end the test. Select the AirPods again in Mac Sound to return to normal monitoring. The test stays off.
- **Screen recording** — Start the test before recording. A supported system capture should keep the existing single path. Stop recording before ending the test. Transitions and unsupported recorders may cause gaps or doubling. Check a short take. Real recording and iPhone handoff in this version still need confirmation.

The stable version’s [timing estimates](https://github.com/tigobrata/Headphone-Relay/blob/main/RELEASE.md#latency-tests) describe normal monitoring. [What we tested here](RELEASE.md#handoff-and-queue-tests)

## Set up once

You’ll need an Apple silicon Mac with macOS 15 or later, AirPods and Ableton Live. Live can run natively or under Rosetta. Hardware testing so far is on macOS 26.5. The download runs without developer tools.

1. Unzip and move **Headphone Relay** to **Applications**. Keep **Uninstall Headphone Relay** for later. Install [BlackHole 2ch](https://existential.audio/blackhole/) separately and reserve it for Live. Keep your usual Mac input and output.
2. With playback stopped, open **Headphone Relay** from Applications and choose **Set Up**. Approve the Mac-wide Game Mode changes described below. If macOS asks for microphone access, **Live AirPods** needs it to read the BlackHole virtual input.
3. In **Live → Settings → Audio**, choose **Live AirPods (0 In, 2 Out)** as output. Set **48 kHz**, **512 samples** and **Main 1/2**. For playback only, choose **No Device** as input.
4. Select your stereo AirPods in Mac Sound. Press Play at low volume. You can now close the window.

**First launch.** The experimental download has an ad hoc signature and no Apple notarization. If macOS cannot verify the developer, review [Apple’s instructions](https://support.apple.com/en-us/102445). Only if you trust this copy, try opening it once, then use **System Settings → Privacy & Security → Open Anyway** if offered. Stop if macOS reports damage or malware. Leave Gatekeeper enabled.

<details>
<summary>Verify the ZIP</summary>

SHA-256 of the 0.3.7 experimental download

```text
2c1283e2c5d04eee932e02cabc2a365255213389541115b36767110ad99a94f4
```

A matching digest confirms you have the same file. See [security notes](SECURITY.md) for what it can verify.

</details>

## Normal monitoring

Outside a test, click the headphones in the menu bar and use the switch inside. Right-click the Dock icon for the same On/Off switch.

**On** starts monitoring at login. Game Mode is requested when Live audio reaches the selected stereo AirPods. Connecting headphones alone won’t start it. The stream can stay warm for 30 seconds while you edit in Live. A headset call takes priority.

- **Switching devices** — Select the AirPods on your iPhone if they don’t switch automatically. The relay goes silent when they leave. Select them again in Mac Sound to return.
- **Screen recording** — During supported macOS system recordings the relay tries to keep a single path to the AirPods so the recording gets one copy while you keep listening. A transition can briefly interrupt or overlap audio. Start recording before playback and check a short take. See [recording limits](Kit/Guide.txt).

**Off** stops monitoring and the relay’s Game Mode requests. Live stays silent on this output until you turn it on again. Closing the window keeps the menu bar and Dock controls available. They return at login. **Quit Headphone Relay** ends any test, closes the controls and leaves your normal monitoring choice in place. Reopen the app from Applications to bring them back.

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
