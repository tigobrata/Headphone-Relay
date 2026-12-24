# Security and support

This source preview is intended for local builds. No downloadable app is authenticated by a Developer ID or notarized by Apple. Only build code you have reviewed and trust. Never disable Gatekeeper or grant Terminal, Python or an unrelated app Accessibility permission for Headphone Relay.

## Report a problem

For ordinary setup or playback problems, use a GitHub issue. Include only the app version, macOS version, Live version, buffer size, sample rate and short steps to reproduce.

For a potential security problem, use **Security → Report a vulnerability** if the repository offers it. Otherwise open an issue titled **Private contact requested** without including details and wait for a private channel. Never publish exploit details, audio, project files, personal paths, device identifiers, passwords, signing material or complete logs. There is no guaranteed response time.

## Permissions and scope

- The monitor needs access to a virtual audio input. BlackHole 2ch is shared. Any app with access to it could hear the signal. Reserve it for Live.
- Setup adds per-user login jobs and a dedicated Core Audio output device. The relay can switch this device to one verified AirPods output during detected system recording. It stores a recovery receipt before switching.
- Setup requests administrator approval for two Mac-wide Game Mode preferences. Install only on a Mac you manage and use one account for setup. Off stops requests. Reset Setup or uninstall to restore the saved preferences.
- The separate banner filter can inspect notification UI through Accessibility. Keep it disabled unless you need it. Revoke its permission after removal.
- A local signature and install receipts help detect accidental changes. They cannot establish publisher identity or protect an already compromised user account.

If something looks wrong, stop Live playback, switch monitoring off and review the [recovery steps](Kit/Guide.txt). Keep your backups. Use a known, trusted build to remove the helpers.
