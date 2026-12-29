# Security and support · Headphone Relay 0.5.0 unified preview · build 50.3

These notes cover the unified preview. [Return to the latest stable version](https://github.com/tigobrata/Headphone-Relay/tree/main).

The download has an ad hoc signature. It has no Developer ID signature or Apple notarization. Gatekeeper can block the first launch. You can inspect the code, build from source or choose to decline. Keep Gatekeeper enabled. Never grant Terminal, Python or an unrelated app Accessibility permission for Headphone Relay.

Download the app from this repository only. Compare the ZIP with the SHA-256 shown on the download page if you can. A matching checksum confirms the published bytes. It cannot verify the publisher or prove the software is safe. For an unidentified developer warning, follow [Apple’s opening guidance](https://support.apple.com/en-us/102445) only if you trust the source. Stop if macOS reports damage, tampering or malware.

## Removing this version

Use **Uninstall Headphone Relay** from this ZIP. It is ad hoc signed, verifies the installed app and asks for confirmation before removal. If the check fails, keep the app and use its own removal option or obtain a matching copy. [Removal steps](README.md#uninstall).

## Report a problem

For ordinary setup or playback problems, use a GitHub issue. Include only the app version and build from About, macOS version, operating mode and short steps to reproduce. Include Live version, buffer size and sample rate if relevant.

For a potential security problem, use **Security → Report a vulnerability** if the repository offers it. Otherwise open an issue titled **Private contact requested** without including details and wait for a private channel. Never publish exploit details, audio, project files, personal paths, device identifiers, passwords, signing material or complete logs. There is no guaranteed response time.

## Permissions and scope

- New installations request Game Mode for eligible stereo AirPods across apps once the user turns Relay on. First launch does not install a driver or request microphone access. Adding Ableton is a separate choice. Earlier Live installs without a valid Universal preference keep their Live-only scope.
- Switching modes checks the login jobs and their receipts. A single user-owned mode record persists across logins. The installer refuses malformed records, symbolic links and multiple hard links. Relay can keep the previously verified Mac setup available after an interrupted Ableton addition.
- The short route can stay active during playback on a separate built-in speaker selected for Mac sound effects. This check can only retain a settled route. It cannot authorize a switch or send audio to the speaker. Changes between system checks can still interrupt playback.

- Set Up also recognizes the 37.15 and 37.16 monitors by their exact executable digests. The 37.16 scheduling experiment has been removed from the runtime. The app contains no experimental Bluetooth sender or firmware commands. The new check for short sounds uses the existing local status file and requires no new permissions. Replacing the monitor may prompt macOS to ask again for virtual input access.
- The optional Ableton monitor needs access to a virtual audio input. BlackHole 2ch is shared. Any app with access to it could hear the signal. Reserve it for Live.
- Setup adds per-user login jobs. Only adding Ableton creates a dedicated Core Audio output device. The relay can switch this device to one verified AirPods output during detected system recording or a verified quiet interval after playback. The short route can keep Game Mode active through pauses. Quit the app before switching versions. It stores a recovery receipt before switching.
- Automatic and Universal Only use a per-user lock while the panel runs. The observer checks ownership, path, link count, size, permissions and the requesting executable’s name. The lock has no contents, drops on process exit and cannot authorize audio routing or administrator actions. Another process running as the same user can impersonate a local app.
- Before changing the route, the app checks a short-lived lock on its private session file. It checks the helper process against its own bundled executable. This local readiness check cannot verify a publisher or Bluetooth performance.
- Build 50.3 can replace four known earlier observer binaries during Set Up. It checks the bundled and installed files, signatures, original settings receipt and login job. It keeps a backup in a local Before-Watcher folder. On macOS 15 and later it can also retain the exact observer shipped with 50.2. Sonoma requires the rebuilt observer. An unknown binary cannot be upgraded this way.
- Setup requests administrator approval for two Mac-wide Game Mode preferences. Install only on a Mac you manage and use one account for setup. Off stops requests. Reset Setup or uninstall to restore the saved preferences.
- The opt-in banner filter can inspect notification UI through Accessibility. Build 33 checks for a live observer and the system Notification Center process. It looks for a recognized Game Mode title and Close action for up to 4.25 seconds after a mode change or 350 ms after a window event, regardless of which app triggered it. It can dismiss a matching alert from another game. Title matching cannot authenticate the sender. Keep it disabled unless you want this behavior. Off stops the helper. Revoke its permission after removal.
- A local signature and install receipts help detect accidental changes. They cannot establish publisher identity or protect an already compromised user account.

If something looks wrong, stop Live playback, switch monitoring off and review the [recovery steps](Kit/Guide.txt). Keep your backups. Use a known, trusted build to remove the helpers.
