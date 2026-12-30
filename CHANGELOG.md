# Version history · 0.5.0 experimental unified preview

## 0.5.0 · Studio Reference · build 50.9

- [Try the AirPods Pro 2 profile](README.md#studio-reference-in-live) on the standard Live output or preview a file before installing. This is the first public build with Studio Reference, Hear Original and Hear Difference.
- Recovers 0.47 dB at 44.1 kHz and 0.49 dB at 48 kHz over the internal comparison builds. Both sides retain fixed peak headroom. The prompt explains why Off can sound louder. [Test results](RELEASE.md#measurements)
- Includes monitor 37.21. Known previous monitors can upgrade in place. The optional profile holds standard audio until you turn it off.

## 0.5.0 · Internal test · build 50.8

The right button opens Studio Reference after a restart and switches between Original and Reference once enabled. Hear Difference sits directly below the comparison button. End Difference restores the side you chose. Live opening BlackHole in both directions no longer triggers a recording warning by itself.

## 0.5.0 · Internal test · build 50.7

Hear Difference isolates the change between Compare Original and Studio Reference. Choose Hear Reference to return. The EQ curve and comparison gains are unchanged.

## 0.5.0 · Internal test · build 50.6

Live can hold both sides of the same BlackHole device open. Studio Reference now keeps working on the standard output in that case. Shortest route and recording safeguards remain in place.

## 0.5.0 · Internal test · build 50.5

- The app explains the latency trade-off before switching from the shortest route. Cancel keeps the current route.
- Studio Reference and its original-sound comparison both hold standard audio. Turn Studio Reference off to let Automatic use the shortest route again.
- The checkmark waits until the previous route closes and the setup and selected pair are verified.

## 0.5.0 · Internal test · build 50.4

- Audition a local stereo mix outside Applications. No installer runs in the player.
- Apply six-band model correction to the selected pair in Live with a level-compensated comparison. The shorter route can resume when correction is off.
- The panel and monitor use a temporary session lock. No profile is saved across quits.

## 0.5.0 · Unified preview · build 50.3

- The same download now targets **macOS Sonoma 14 and later on M1 and newer Macs**, including setup, Game Mode helpers and the uninstaller. [Sonoma test coverage](RELEASE.md#macos-sonoma)
- If Core Audio cannot report which apps use the output on Sonoma, the optional Ableton setup stops before changing any audio devices. Regular AirPods playback remains available.
- Keeps the 37.17 audio monitor and existing mode choices. If you use the optional banner filter, macOS may ask you to approve the rebuilt helper again.

## 0.5.0 · Unified preview · build 50.2

- New installs start in Automatic. Choose your AirPods in Mac Sound, turn Relay on and close the window. No driver or microphone permission is needed for everyday Mac playback.
- **Set Up Ableton** adds the optional BlackHole-based output for silent handoff, recording protection and automatic shorter routing. An interrupted addition can be retried while the global request stays available.
- **Operating Mode** replaces the two separate controls. Choose Automatic, Ableton Only or Universal Only. Existing Live installs keep their previous global scope. Select Automatic for the shorter path.
- Off persists across logins. Switching to Universal Only pauses the Live output. The matching uninstaller skips audio devices on Mac-only installs.
- Retains the monitor, route guard, Game Mode helpers and banner filter from [build 50.1](https://github.com/tigobrata/Headphone-Relay/tree/233692538db06fa83771a3a9405169da2fc7257b).

## 0.5.0 · Unified preview · build 50.1

- Choose Standard or Lower Latency in the Ableton Live submenu. Standard is the default.
- Universal replaces the temporary Force Game Mode checkbox. It remembers your choice, works alongside either Live route and uses native AirPods audio in other apps.
- The optional banner filter listens for new Notification Center windows as well as Game Mode changes. Settings checks the actual running helper and offers setup again for an older or stopped copy.
- Retains the 37.17 monitor and route guard, the existing Game Mode observer and the 37.9 session. Includes a matching uninstaller.

**Latest stable · [Headphone Relay 0.3.6](https://github.com/tigobrata/Headphone-Relay/tree/main)** for Ableton Live. New latency work and Universal builds stay experimental until explicitly promoted. Their version numbers track separate experiments.

[Download 0.3.6 for Mac](https://raw.githubusercontent.com/tigobrata/Headphone-Relay/main/Headphone-Relay-0.3.6-with-Uninstaller-macOS.zip) · [Stable source checkpoint](https://github.com/tigobrata/Headphone-Relay/tree/stable-0.3.6) · [Latency tests](https://github.com/tigobrata/Headphone-Relay/blob/stable-0.3.6/RELEASE.md#latency-tests)

**Upgrading from 0.3.4?** Click the headphones to see the switch, then use the switch to change playback. The audio engine is unchanged. The stable Mac download is ad hoc signed and has no Apple notarization.

## 0.3.7 · Experimental lower latency

- **Build 37.17** restores the standard monitor’s full callback budget without adding a buffer block. The shorter path checks that the AirPods stream is still running just before switching. Settings marks the modes that stay on during silence. The optional banner filter now covers all games while Relay is on. Existing users can choose the broader scope by removing and enabling the filter again. See [measurements and remaining limits](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#switching-and-pauses).
- **Build 37.16** (local timing experiment, retired in 37.17) — The standard monitor can pick up a newer audio block by reading closer to the output deadline. Live keeps its 512 samples at 48 kHz. The shorter route and the wireless setting stay the same. Timing tests used silence. A listening test is pending.
- **Build 37.15** can switch to the shorter route during an edit after two groups of separated hits. A late audio block during the pause cancels this new check. The app and monitor both show build 37.15.
- **Build 37.14** keeps the shorter route when another app plays only through the separate built-in speaker selected for Mac sound effects. Live stays on AirPods. This build retains the 37.13 audio monitor.
- **Build 37.13** checks for the shorter route sooner when you pause to edit. It checks again for resumed playback, handoff and recording just before it asks macOS to switch. The audio buffer stays at 512 samples.
- **Build 37.12** can request Game Mode for repeated short notes after another app stops using the AirPods. The audio buffer stays at 512 samples.
- **Build 37.11** adds **Force Game Mode** to Settings and the Dock menu. It can request Game Mode while other apps play directly to AirPods. It starts unchecked and changes no routing. The automatic mode checks for continued sound in Live after another app releases the AirPods. This can shorten the wait to request Game Mode. The audio buffers and the Bluetooth settings stay the same. Tested only in simulation.
- **Build 37.10** can make the shorter route available again after an early playback interruption. It requires fresh evidence of clean playback and a quiet edit. A new missed block during the pause cancels the switch. The audio buffers and Bluetooth mode stay the same.
- **Build 37.9** waits for the replacement Game Mode helper to start during an eligible pause. A failed launch leaves standard audio in place. The 512-sample setting and audio processing are unchanged.
- **Build 37.8** tries to recover an isolated short sound during an existing queue correction. The buffer, regular playback delay and shorter route stay the same. Tested only in simulation.
- **Build 37.7** sends the Game Mode request closer to the end of the existing 350 ms safety window. It waits during competing playback at startup and tolerates a brief loss of the system signal during a verified session. Device loss and handoff still take precedence. This build changes the observer, with no change to the audio processing or buffers.
- **Build 37.6** can recognize two short phrases during the same editing session and try the shorter path after a quiet pause. This local experiment keeps the 512-sample buffer. See [test details](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#what-changed).
- **Build 37.5** fixes missed lower-latency switches after short phrases. The app waits for real audio progress, recognizes a routine status update immediately before a pause and cancels on an unexplained gap. Live can stay open. [Read the simulated checks and limitations](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#what-changed).

- **Build 37.4** prepares the output callback while the relay fills its existing buffer. A late start can preserve one short attack when the audio that would be skipped is digital silence. This affects the standard route at 48 kHz with 512 samples. Hardware results are pending.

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
