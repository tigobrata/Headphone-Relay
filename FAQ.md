# Headphone Relay FAQ

[Download and setup](README.md#set-up-once) · [Versions](README.md#experimental-builds) · [Uninstall](README.md#uninstall)

## Can I use Headphone Relay on an M1 running Sonoma?

The [unified preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#set-up-once) targets **Apple silicon from M1 onward and macOS 14 or later**. Choose **About** to check your build. Sonoma support starts with **50.3**. Studio Reference requires **50.9** or later.

[Apple supports Game Mode on Sonoma](https://support.apple.com/en-us/105118) for compatible full-screen games. Relay also needs macOS to honor a background request. We verified the package and simulated setup on a newer Mac. [Testing on an M1 running Sonoma](https://github.com/tigobrata/Headphone-Relay/issues/1) is still open.

## Why doesn’t Apple leave Game Mode on all the time?

Apple hasn’t explained that decision in its [Game Mode guide](https://support.apple.com/en-us/105118). The guide describes a trade-off. Game Mode doubles the Bluetooth sampling rate to reduce wireless latency. It also prioritizes the game on the CPU and GPU, which can slow background work. Apple normally turns it on for a full-screen game.

Headphone Relay asks macOS for Game Mode outside that usual setting. Apple could change how this works in a future update.

## How much extra battery does Game Mode use?

**We measured a 0.34 W difference in average Mac power.** The actual effect on battery life is still unknown.

We tested one M4 Pro Mac on macOS 26.5 for about two minutes, plugged in with AirPods Pro 2 selected and no audio playing. The whole Mac averaged **26.50 W off** and **26.84 W on**. We compared four pairs of short periods. Game Mode drew less power in two pairs and more in two. Background activity varied enough that we can’t attribute the difference to Game Mode alone.

## What would that mean over a workday?

If that 0.34 W difference held on battery, count only the hours when a playback-triggered request would have ended. For example, if it already runs for six hours of an eight-hour session, keeping it on adds **two hours**.

| Extra time on | Extra energy | 70 Wh battery | 100 Wh battery |
| ---: | ---: | ---: | ---: |
| 2 hours | 0.68 Wh | 1.0% | 0.7% |
| 4 hours | 1.36 Wh | 1.9% | 1.4% |
| 8 hours | 2.72 Wh | 3.9% | 2.7% |

These are illustrative shares of a full Mac battery. We didn’t measure battery drain during playback or AirPods battery life. [Test method and results](https://github.com/tigobrata/Headphone-Relay/blob/251fcd0c1f04bdb141bfb34bfe6c6a723e643d5e/RELEASE.md#switching-and-pauses).

To estimate a different battery size, multiply 0.34 W by the extra hours. Divide the resulting watt-hours by your battery’s current full capacity in watt-hours and multiply by 100. A Mac that normally lasts eight hours on an 88 Wh charge would lose roughly 14 minutes if it drew an extra 0.34 W for the entire charge.

## Should I keep it on while I edit?

For repeated play, pause and edit cycles, keeping it on can help. We saw six gaps longer than 16 ms between audio callbacks across three 10-second periods as Game Mode started. Across three equally long periods with it already running, we saw none. We used silence, so we can’t tell how many of those gaps a listener would hear.

Stable 0.3.6 requests Game Mode automatically during Live playback. In the [unified preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#settings), **Automatic** and **Universal Only** keep requesting Game Mode with eligible AirPods selected, even through silence. The AirPods may still need time to wake up.

## Which setting should I use?

For everyday Ableton sessions on macOS 15 or later, [0.3.6 is the stable download](README.md). To try faster AirPods across apps, use the [0.5.0 unified preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified). Choose AirPods in Mac Sound, turn on Headphone Relay and close the window. Keep the app running.

New installs start in **Automatic**. To change it, open the gear menu and choose **Operating Mode**.

| Mode | When to use it |
| --- | --- |
| **Automatic** | You want a Game Mode request across apps. If you also set up Live AirPods, Relay checks for a safe chance to shorten that route while you edit. |
| **Ableton Only** | You want standard Live monitoring and a Game Mode request that follows playback and editing. |
| **Universal Only** | You only want the global request. Live AirPods is silent until you switch back. Apps using ordinary Mac audio may fall back to speakers. |

Upgrading from an earlier Live build? Relay keeps your previous scope. Existing Live users start in Ableton Only unless they enabled Universal in 50.1. Choose Automatic to use both features.

## Can I produce on AirPods Pro 2 with Studio Reference?

The [0.5.0 preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#studio-reference-in-live) offers an optional EQ for AirPods Pro 2 with Noise Cancellation. Try it for writing, arrangement and mix checks. Your ear tips, seal and ears affect the result. Compare a familiar track and check bass, vocals and cymbals on another system before mastering. The EQ operates on the standard Live output and in the file preview. Other Mac apps keep their usual sound.

## Why is Studio Reference quieter?

EQ can raise individual peaks. Relay reserves headroom and matches the original for comparison. Expect about **4.6 dB less level** than Off, depending on the mix. It uses fixed gain without compression or extra buffering. The shortest Live route skips EQ, so enabling correction can switch to standard monitoring and change latency. [See the measurements](https://github.com/tigobrata/Headphone-Relay/blob/experimental-unified/RELEASE.md#measurements).

Use **Hear Original** for a matched comparison. **Hear Difference** plays the subtraction, including phase differences. Keep your volume low. The full mix or original level can return when you leave Difference, choose Off or begin recording.

## Do I need BlackHole for Firefox or other apps?

No. In the unified preview, other apps can use their regular AirPods output. No virtual device or microphone permission is required for that. The older 0.4.0 experiment used a different virtual output.

Only the optional **Live AirPods** output needs BlackHole 2ch. For silent handoff and supported screen recordings, follow [Set Up Ableton](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#optional-ableton-setup). If that step fails, you can retry it from Settings.

## Does 30 ms mean I hear a note 30 ms after pressing a key?

No. That number is the Bluetooth delay reported by macOS after Game Mode settled. Other parts of the audio path add delay. Our [stable playback estimate](README.md#how-much-faster-was-036) went from about 171 ms to 72 ms. We haven’t established a repeatable physical key-to-ear result for every route.

## Which output do I select?

- **Mac Sound** — choose your actual AirPods.
- **Ableton Live** — choose **Live AirPods** to keep the audio engine connected during handoff. Leave the Mac’s system output on the AirPods.
- **Other apps** — apps using the normal Mac output go straight to the AirPods. A global Game Mode request can affect that Bluetooth link. It doesn’t route those apps through the relay or guarantee a particular delay.

## What happens when my iPhone takes the AirPods?

With **Live AirPods** set up and active, Live stays connected to that output and Relay waits silently. Select the AirPods again in Mac Sound to resume. You can manually select them on the iPhone if automatic switching doesn’t happen. Other apps using the Mac’s normal output may switch to speakers.

## Can I hide the Game Mode banner?

In the [0.5.0 preview](https://github.com/tigobrata/Headphone-Relay/tree/experimental-unified#hide-game-mode-banners), choose **Settings → Hide Game Mode banners**. Allow Accessibility access only for **Live Banner Filter**. If the helper is older or stopped, use **Set Up Banner Filter**. Reopen Settings to check that it’s running.

The helper tries to dismiss Game Mode banners across all apps, including games, while Relay is on. A banner may flash or be missed. [Two tests](https://github.com/tigobrata/Headphone-Relay/blob/experimental-unified/RELEASE.md#measurements) logged removals 52 ms and 40 ms after storage. Those times don’t tell us how long a banner was visible. **Off** stops filtering. Audio works without Accessibility access.

## Why does macOS ask for microphone access?

The dedicated Live output uses an audio monitor that reads BlackHole 2ch, a virtual input. Keep it dedicated to Live. The monitor doesn’t open a physical microphone or save recordings. See the privacy notes for [stable](PRIVACY.md) or the [unified preview](https://github.com/tigobrata/Headphone-Relay/blob/experimental-unified/PRIVACY.md).

## Does Off undo the setup?

**Off** stops monitoring and releases Relay’s Game Mode request. The dedicated Live output goes silent. Other apps using normal Mac audio keep playing. The two Mac-wide setup settings remain in place so you can switch back on. **Settings → Maintenance → Reset Setup** restores the saved settings. To remove the app and its output, follow the [uninstall steps](README.md#uninstall).
