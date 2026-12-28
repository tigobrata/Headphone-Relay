# Headphone Relay FAQ

[Download and setup](README.md#set-up-once) · [Versions](README.md#experimental-builds) · [Uninstall](README.md#uninstall)

## Why doesn’t Apple leave Game Mode on all the time?

Apple hasn’t explained that decision in its [Game Mode guide](https://support.apple.com/en-us/105118). The guide describes a trade-off. Game Mode doubles the Bluetooth sampling rate to reduce wireless latency. It also prioritizes the game on the CPU and GPU, which can slow background work. Apple normally turns it on for a full-screen game.

Headphone Relay asks macOS for Game Mode outside that usual setting. Apple could change how this works in a future update.

## How much extra battery does Game Mode use?

**We measured a 0.34 W difference in average Mac power.** The actual effect on battery life is still unknown.

We tested one M4 Pro Mac on macOS 26.5 for about two minutes, plugged in with AirPods Pro 2 selected and no audio playing. The whole Mac averaged **26.50 W off** and **26.84 W on**. We compared four pairs of short periods. Game Mode drew less power in two pairs and more in two. Background activity varied enough that we can’t attribute the difference to Game Mode alone.

## What would that mean over a workday?

If that 0.34 W difference held on battery, count only the hours when automatic mode would have switched off. For example, if it already runs for six hours of an eight-hour session, keeping it on adds **two hours**.

| Extra time on | Extra energy | 70 Wh battery | 100 Wh battery |
| ---: | ---: | ---: | ---: |
| 2 hours | 0.68 Wh | 1.0% | 0.7% |
| 4 hours | 1.36 Wh | 1.9% | 1.4% |
| 8 hours | 2.72 Wh | 3.9% | 2.7% |

These are illustrative shares of a full Mac battery. We didn’t measure battery drain during playback or AirPods battery life. [Test method and results](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#switching-and-pauses).

To estimate a different battery size, multiply 0.34 W by the extra hours. Divide the resulting watt-hours by your battery’s current full capacity in watt-hours and multiply by 100. A Mac that normally lasts eight hours on an 88 Wh charge would lose roughly 14 minutes if it drew an extra 0.34 W for the entire charge.

## Should I keep it on while I edit?

For repeated play, pause and edit cycles, keeping it on can help. We saw six gaps longer than 16 ms between audio callbacks across three 10-second periods as Game Mode started. Across three equally long periods with it already running, we saw none. We used silence, so we can’t tell how many of those gaps a listener would hear.

Stable 0.3.6 requests Game Mode automatically during Live playback. In the [unified preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#settings), **Universal** can keep the request active through silence. The AirPods may still need time to wake up.

## Which setting should I use?

For everyday Ableton sessions, [0.3.6 is the stable download](README.md). The [0.5.0 preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified) gives you two independent choices in Settings.

- **Ableton Live → Standard** uses the regular relay path and follows playback by default.
- **Ableton Live → Lower Latency** tries a shorter path during a quiet edit. Its checkmark saves your choice. Look for **Lower latency active** to confirm the switch.
- **Universal** keeps Game Mode requested for eligible stereo AirPods, including outside Live. You can combine it with either Live route. It replaces the temporary Force Game Mode switch from 0.3.7.

In the older 0.4.0 experiment, Universal meant choosing a virtual output inside another app. In 0.5.0, other apps use their usual Mac output. You still need BlackHole 2ch for setup. Only the dedicated Live output has silent handoff and recording protection.

## Does 30 ms mean I hear a note 30 ms after pressing a key?

No. That number is the Bluetooth delay reported by macOS after Game Mode settled. Other parts of the audio path add delay. Our [stable playback estimate](README.md#how-much-faster-was-036) went from about 171 ms to 72 ms. We haven’t established a repeatable physical key-to-ear result for every route.

## Which output do I select?

- **Mac Sound** — choose your actual AirPods.
- **Ableton Live** — choose **Live AirPods** to keep the audio engine connected during handoff. Leave the Mac’s system output on the AirPods.
- **Other apps** — apps using the normal Mac output go straight to the AirPods. A global Game Mode request can affect that Bluetooth link. It doesn’t route those apps through the relay or guarantee a particular delay.

## What happens when my iPhone takes the AirPods?

Live stays on **Live AirPods** and the relay waits silently. Select the AirPods again in Mac Sound to resume. You can manually select them on the iPhone if automatic switching doesn’t happen. Other apps using the Mac’s normal output may switch to speakers.

## Can I hide the Game Mode banner?

In the [0.5.0 preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#hide-game-mode-banners), choose **Settings → Hide Game Mode banners**. Allow Accessibility access only for **Live Banner Filter**. If the helper is older or stopped, use **Set Up Banner Filter**. Reopen Settings to check that it’s running.

The helper tries to dismiss Game Mode banners across all apps, including games, while Relay is on. A banner may flash or be missed. [Two tests](https://github.com/tigobrata/Headphone-Relay/blob/experimental-unified/RELEASE.md#measurements) logged removals 52 ms and 40 ms after storage. Those times don’t tell us how long a banner was visible. **Off** stops filtering. Audio works without Accessibility access.

## Why does macOS ask for microphone access?

The audio monitor reads BlackHole 2ch, a virtual input. Keep it dedicated to Live. The monitor doesn’t open a physical microphone or save recordings. See [privacy and permissions](PRIVACY.md).

## Does Off undo the setup?

**Off** stops monitoring and releases Relay’s Game Mode request. Live stays silent on this output. The two Mac-wide setup settings remain in place so you can switch back on. **Settings → Maintenance → Reset Setup** restores the saved settings. To remove the app and its output, follow the [uninstall steps](README.md#uninstall).
