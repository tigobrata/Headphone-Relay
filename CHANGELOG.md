# Version history · 0.3.7 experimental lower latency

**Latest stable · [Headphone Relay 0.3.6](https://github.com/tigobrata/Headphone-Relay/tree/main)** for Ableton Live. New latency work and Universal builds stay experimental until explicitly promoted. Their version numbers track separate experiments.

[Download 0.3.6 for Mac](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/main/Headphone-Relay-0.3.6-with-Uninstaller-macOS.zip) · [Stable source checkpoint](https://github.com/tigobrata/Headphone-Relay/tree/stable-0.3.6) · [Latency tests](https://github.com/tigobrata/Headphone-Relay/blob/stable-0.3.6/RELEASE.md#latency-tests)

**Upgrading from 0.3.4?** Click the headphones to see the switch, then use the switch to change playback. The audio engine is unchanged. The stable Mac download is ad hoc signed and has no Apple notarization.

## 0.3.7 · Experimental lower latency

- **Build 37.3** automatically checks a pair of Live instances from the same installation using Live AirPods. Both must follow the selected AirPods before the status changes to Lower latency. A switch of owner, split route or extra client triggers fallback. No change to Live preferences, the audio monitor or the 512-sample buffer.

- **Build 37.2** replaces the manual latency test with a background check during quiet editing after playback. The Dock and Settings show a checkmark only after the faster path is ready. Temporary conflicts keep standard audio running without a dialog. Off, Quit and handoff restore the original output. The monitor, buffer settings and Game Mode components are unchanged.

- **Build 37.1** shows the release channel and version below the switch. Click it to open the native About window. The audio components are unchanged. Keep the uninstaller from the same ZIP.

- **Build 37** added **Test Lower Latency** to Headphone Relay’s Dock menu and Settings. The experiment is temporary. Normal monitoring stays the default.
- Temporarily replace BlackHole with the selected stereo AirPods on the existing output, request Game Mode, then restore the original path. Preserve the 512-sample buffer.
- Keep a single route through supported screen capture once the test has settled. Exit on handoff, conflicting audio or mic use. A matching recovery receipt allows restoration after interruption.
- Include a matching 0.3.7 uninstaller. [Tests and limits](RELEASE.md)

## 0.4.0 · Experimental Universal preview

- **Build 40.1** shows the release channel and version below the switch. Click it to open the native About window. The audio components are unchanged. Keep the uninstaller from the same ZIP.

[Download the preview](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/experimental-universal/Headphone-Relay-Universal-0.4.0-experimental-with-Uninstaller-macOS.zip) · [Setup and test coverage](https://github.com/tigobrata/Headphone-Relay/tree/experimental-universal)

Select **Headphone Relay** as the output in a compatible app. The preview follows the active source automatically or lets you limit it to one app. Real playback in other DAWs still needs testing. This is a separate experiment. Keep 0.3.6 for Ableton sessions you rely on.

## 0.3.6 · Latest stable for Ableton Live

- **Build 36.1** shows the release channel and version below the switch. Click it to open the native About window. The audio components are unchanged. Keep the uninstaller from the same ZIP.

- The earlier packaging update added **Uninstall Headphone Relay**. That packaging update left the 42 files in the listening app unchanged.

- Clicking the menu bar icon opens a small row with the app name, current state and On/Off switch. Opening and dismissing it leaves playback alone. The Dock controls remain available.
- Added the Mac ZIP to the repository file list and documented the timing tests. The estimate on one Mac was about 171 ms directly and 72 ms with the relay after Game Mode settled. The 30 ms reading covered the Bluetooth portion alone.
- Checked all 42 files in both the 0.3.4 and 0.3.6 apps. Only the panel executable, app metadata, guide and signature record changed. The monitor, Game Mode and recording helpers are identical.

[Compare 0.3.4 and 0.3.6](https://github.com/tigobrata/Headphone-Relay/compare/1bbee2309e392e28f9b8b8e8de3638121e9c13dc...2da817000e1ffd40c3c6fabc74e7d8d24e438669)

## 0.3.5 · Internal preview

Tried a larger menu bar panel. It was simplified before public release. There was no public 0.3.5 download.

## 0.3.4 · Dock controls

- Kept the app in the Dock so the controls are reachable on Macs with a crowded menu bar. Click to open the window, or right-click to switch the relay on or off.
- A click on the menu bar icon still switched audio immediately in this version.

[View 0.3.4](https://github.com/tigobrata/Headphone-Relay/tree/1bbee2309e392e28f9b8b8e8de3638121e9c13dc)

## 0.3.3 · First downloadable Mac beta

- Added a prebuilt Mac ZIP and a menu bar switch. The switch stays accessible when the window closes and can start at login.

[View 0.3.3](https://github.com/tigobrata/Headphone-Relay/tree/503ac2b6be8371eb86e5b196caed474fbc4e0fe5)

## 0.3.2 · Automatic Game Mode and recording protection

- Included Game Mode approval in setup. The switch manages monitoring and Game Mode together across logins.
- Added automatic detection of supported system recordings and a temporary single audio path to reduce doubling. Automatic transitions were tested with simulated devices.

## 0.3.1 · Initial public source preview

- Introduced the Headphone Relay app for Ableton Live with a dedicated stereo output, a single monitoring switch and silent handoff when the AirPods leave the Mac. Game Mode required separate setup.
