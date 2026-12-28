# Security and support · Headphone Relay Universal 0.4.0 experimental · build 40.1

Use this preview on a clean test Mac. It shares BlackHole and Mac-wide Game Mode preferences with the stable Ableton version. Avoid installing both versions together. [Check the included versions](RELEASE.md#versions-in-this-download).

The download has an ad hoc signature. It has no Developer ID signature or Apple notarization. Gatekeeper can block the first launch. You can inspect the code, build from source or choose to decline. Keep Gatekeeper enabled. Never grant Terminal, Python or an unrelated app Accessibility permission for Headphone Relay.

Download the app from this repository only. Compare the ZIP with the SHA-256 shown on the download page if you can. A matching checksum confirms the published bytes. It cannot verify the publisher or prove the software is safe. For an unidentified developer warning, follow [Apple’s opening guidance](https://support.apple.com/en-us/102445) only if you trust the source. Stop if macOS reports damage, tampering or malware.

## Removing this version

Use **Uninstall Headphone Relay Universal** from this ZIP. It is ad hoc signed, verifies the installed app and asks for confirmation before removal. If the check fails, keep the app and use its own removal option or obtain a matching copy. [Removal steps](README.md#uninstall).

## Report a problem

For ordinary setup or playback problems, use a GitHub issue. Include only the app version and build from About, macOS version, source app version, buffer size, sample rate and short steps to reproduce.

For a potential security problem, use **Security → Report a vulnerability** if the repository offers it. Otherwise open an issue titled **Private contact requested** without including details and wait for a private channel. Never publish exploit details, audio, project files, personal paths, device identifiers, passwords, signing material or complete logs. There is no guaranteed response time.

## Permissions and scope

- The monitor needs access to a virtual audio input. BlackHole 2ch is shared. Any app with access to it could hear the signal. Reserve it for Headphone Relay. A bundle identifier helps filter sources and can be copied by another local app. Use a separate device for confidential audio.
- Setup adds per-user login jobs for the audio services and menu bar control and a dedicated Core Audio output device. The relay can switch this device to one verified AirPods output during detected system recording. It stores a recovery receipt before switching.
- Setup requests administrator approval for two Mac-wide Game Mode preferences. Install only on a Mac you manage and use one account for setup. Off stops requests. Reset Setup or uninstall to restore the saved preferences.
- The separate banner filter can inspect notification UI through Accessibility. Keep it disabled unless you need it. Revoke its permission after removal.
- A local signature and install receipts help detect accidental changes. They cannot establish publisher identity or protect an already compromised user account.

If something looks wrong, stop playback, switch monitoring off and review the [recovery steps](Kit/Guide.txt). Keep your backups. Use a known, trusted build to remove the helpers.
