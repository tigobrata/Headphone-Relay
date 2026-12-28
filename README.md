# Headphone Relay Universal

**0.4.0 experimental · Apple silicon · macOS 15 or later**

[Download the experimental Mac ZIP](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-universal/Headphone-Relay-Universal-0.4.0-experimental-with-Uninstaller-macOS.zip) · [Latest stable · 0.3.6 for Ableton Live](https://github.com/tigobrata/Headphone-Relay/tree/main) · [Version history](CHANGELOG.md) · [Uninstall](#uninstall) · [Component versions](RELEASE.md#versions-in-this-download)

**Universal is a separate experiment.** The recommended Ableton version is 0.3.6. For tests of a shorter Ableton audio path, see the [lower-latency experiment](https://github.com/tigobrata/Headphone-Relay/tree/experimental-lower-latency).

Select **Headphone Relay** as the stereo output in an app. With the AirPods selected in Mac Sound, the relay requests Game Mode when audio plays. It follows the app that owns the output and waits silently if the AirPods leave the Mac.

**Test on a clean installation.** Keep 0.3.6 if you rely on it. The preview has its own app, device and helpers, but both versions need BlackHole and the same Mac-wide Game Mode settings. The preview refuses to take over an earlier installation. Avoid running or installing both on one Mac.

**0.4.0 · Experimental · build 40.1.** Click the version below the switch or choose **About** in the app menu or Settings to see the exact build.

<img src="docs/monitoring.png" width="356" alt="Headphone Relay 0.4.0 showing the Experimental label underneath the switch">

## Try it

1. Install [BlackHole 2ch](https://existential.audio/blackhole/) and reserve it for this test. Leave the Mac’s output on the AirPods. Keep BlackHole and Headphone Relay out of the system defaults.
2. Unzip and move **Headphone Relay Universal** to **Applications**. Keep **Uninstall Headphone Relay Universal** for later. Open the main app. With playback stopped, choose **Set Up**. Allow **Live AirPods** to read the BlackHole virtual input if asked. The monitor never opens a physical microphone.
3. Approving Game Mode changes two Mac-wide preferences. Games can run in Game Mode while windowed or in the background. This can affect performance. **Off** stops the relay and its Game Mode requests. **Settings → Maintenance → Reset Setup** restores the saved preferences.
4. Choose **Headphone Relay** inside one app, then start playback at low volume. Use stereo channels 1/2. Keep the buffer your project needs.

The app uses an ad hoc signature and has no Apple notarization. macOS may block it. Read [Apple’s opening guidance](https://support.apple.com/en-us/102445) and the [security notes](SECURITY.md) before proceeding. Keep Gatekeeper enabled. Stop if macOS reports damage or malware.

## Try switching to your iPhone and back

Leave **Headphone Relay** selected in your app. Switch the AirPods to your iPhone, then choose them again from the speaker icon in the Mac menu bar or **Control Center → Sound**. Check whether audio returns without reopening the app’s audio settings. This handoff still needs verification in each app.

## One switch

Click the menu bar headphones to see the On/Off switch. Opening or dismissing it leaves playback alone. Right-click the Dock icon for the same choice. With the relay off, its output is silent.

**Settings → Source App → Automatic** follows a single identifiable app using the output. **Limit to One App** saves a restriction by app identifier. It cannot redirect an app or split audio that has already been mixed. Return to Automatic to clear the restriction.

| App | Where to try the output |
| --- | --- |
| Ableton Live | Settings → Audio → Audio Output Device |
| [Logic Pro](https://support.apple.com/guide/logicpro/lgcpebe7fb26/mac) | Settings → Audio → Devices → Output Device |
| [FL Studio](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/envsettings_audio.htm) | Options → Audio settings → Output |
| Other Mac apps | Look for a Core Audio output selector inside the app. |

Apps that can only play to the system default are outside this preview. A separate audio helper can have a different identity from its window, which can affect restrictions and editing grace. Different apps writing to the same virtual device block playback. Instances of the same app may mix.

## What has been tested?

The routing tests use simulated audio clients, including Logic Pro, FL Studio, Live and an unrelated media app. Real playback across those apps, real recording transitions, handoff and a clean first launch are still unverified in this build. This is a compatibility experiment. **There is no new latency figure for 0.4.0.** The [earlier Ableton measurements](https://github.com/tigobrata/Headphone-Relay/blob/stable-0.3.6/RELEASE.md#latency-tests) apply to the original relay.

A supported 48 kHz system recording may temporarily move playback to a single direct route. Game Mode may stop during capture. Transitions can cause a gap or overlap and some recorders can still capture two copies. Test a short take first. If your phone does not switch automatically, select the AirPods on the phone.

[Setup, handoff and removal](Kit/Guide.txt) · [Privacy](PRIVACY.md) · [Test coverage](RELEASE.md)

## Verify the download

SHA-256 for the experimental ZIP

```text
af84de61eed40986b3c0bbdc3918887bc7ac1c3f70eb3ab00d5a4c75a59e7fc1
```

## Uninstall

1. Stop playback and recording. Choose a different output in every audio app.
2. Quit **Headphone Relay Universal** with Command-Q. Open **Uninstall Headphone Relay Universal** from this download.
3. Confirm **Uninstall**. macOS may ask to restore the saved Game Mode preferences. The uninstaller removes the helpers and login items, checks the dedicated output and moves the matching app to the Trash. BlackHole, projects and backups stay in place.

If you use a different build, open its own **Settings → Maintenance → Uninstall Headphone Relay** before moving that app to the Trash. If you enabled the optional banner filter, remove its Accessibility permission in System Settings.

## Build from source

On an Apple silicon Mac with Apple Command Line Tools and Python 3.11 or later, use a fresh destination folder.

```sh
python3 -I -B build.py ../UniversalBuild
```

This builds and tests the app locally. Use the resulting app for setup. The scripts in the source tree are templates.

## License

You may use, study, modify and share copies at no charge under the [Headphone Relay License](LICENSE). Paid studio work and selling your music are fine. Selling the software, charging for access or including it in a paid bundle is prohibited.

Independent of Apple, Ableton, Image-Line and Existential Audio. See [component notices](NOTICES.md).
