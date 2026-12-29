"""Check published app versions and download integrity without installing anything."""
from pathlib import Path
import ast, hashlib, plistlib, zipfile, runpy

root = Path(__file__).resolve().parents[1]
def check(ok, message):
    if not ok:
        raise SystemExit(message)

def read(name):
    return (root / name).read_text(encoding="utf-8")

def version(info):
    return info["CFBundleShortVersionString"], info["CFBundleVersion"]

panel = plistlib.loads((root / "panel.plist").read_bytes())
release = version(panel)[0]
build = ast.parse(read("build.py"))
declared = [node.value.value for node in build.body if isinstance(node, ast.Assign)
            and any(isinstance(t, ast.Name) and t.id == "version" for t in node.targets)
            and isinstance(node.value, ast.Constant)]
check(declared == [release], "Build and panel versions disagree")
for name in ("README.md", "CHANGELOG.md", "RELEASE.md", "PRIVACY.md", "SECURITY.md"):
    check(release in "\n".join(read(name).splitlines()[:8]), f"{name} needs a {release} review")
packages = list(root.glob("Headphone-Relay-*-macOS.zip"))
check(len(packages) == 1, "Expected one Mac ZIP on this branch")
package = packages[0]
check(f"-{release}-" in package.name and package.name in read("README.md"), "Check download link")
check(hashlib.sha256(package.read_bytes()).hexdigest() in read("README.md"), "Check download hash")
with zipfile.ZipFile(package) as archive:
    runpy.run_path(str(root / "checks/compatibility.py"))["check_archive"](archive)
    entries = [plistlib.loads(archive.read(k)) for k in archive.namelist() if k.endswith("/Contents/Info.plist")]
check(len(entries) == 5, "Expected four app bundles and one removal companion")
companion = [i for i in entries if i["CFBundleIdentifier"] == panel["CFBundleIdentifier"] + ".uninstall"]
check(len(companion) == 1 and version(companion[0]) == version(panel), "Uninstaller version mismatch")
check(companion[0]["CFBundleName"] == "Uninstall " + panel["CFBundleName"], "Wrong uninstaller")
entries.remove(companion[0])
by_id = {i["CFBundleIdentifier"]: i for i in entries}
for key in ("panel", "monitor", "banner", "session"):
    name = key + ".plist"
    data = plistlib.loads((root / name).read_bytes())
    actual = by_id.pop(data["CFBundleIdentifier"])
    check(version(actual) == version(data), f"{name} differs from download")
    check(actual.get("LSMinimumSystemVersion") == data.get("LSMinimumSystemVersion") == "14.0",
          f"{name} requires a different macOS release")
    if key == "panel":
        check(actual.get("HRReleaseChannel") == panel.get("HRReleaseChannel"),
              "The installed release label must match the source")
        check(actual["CFBundleDisplayName"] == panel["CFBundleDisplayName"], "Wrong product name")
    check(f"Release {release} " in read(name), f"Check release label in {name}")
    check(f"\x60{name}\x60 | {version(data)[0]} | {version(data)[1]} |" in read("RELEASE.md"),
          f"Check the component table for {key}")
readme = read("README.md")
stable = "0.3.6"
if release == stable:
    check("/tree/experimental-universal" in readme and "Headphone-Relay-Universal-" in readme,
          "Link the experimental branch and download")
print(f"Verified {release}, four bundle versions, uninstaller, download checksum and release documentation")

# Only an explicit promotion can make a new version the default download.
channel = "main" if release == stable else (
    "experimental-universal" if "Universal" in package.name else "experimental-unified")
check((channel != "main") == ("-experimental-" in package.name), "Wrong ZIP channel")
check(f"/{channel}/{package.name}" in readme, "Wrong branch in download URL")
first = "\n".join(readme.splitlines()[:8]).lower()
check(("latest stable" if channel == "main" else "experimental") in first, "Label the download channel")
check(f"{stable} · Latest stable" in read("CHANGELOG.md"), "Check stable release history")
if channel == "main":
    for branch in ("experimental-universal", "experimental-unified"):
        check(f"/tree/{branch}" in readme, f"Missing experimental branch {branch}")
if channel == "experimental-unified":
    check("automatic_allowed()" in read("Kit/Components/Source/Launcher.c"), "Missing Live route preference gate")
    check("sync_universal" in read("Kit/Components/Source/choices.h"), "Missing Universal release gate")
    with zipfile.ZipFile(package) as archive:
        guard = archive.getinfo("Headphone Relay.app/Contents/Helpers/RouteGuard")
        check(guard.external_attr >> 16 & 0o111, "Guard missing or not executable")
        kit = "Headphone Relay.app/Contents/Resources/Kit/Components/"
        gm = "Optional/Live AirPods Game Mode/"
        mon = archive.getinfo(kit + "Live AirPods.app/Contents/MacOS/LiveAirPods")
        check(mon.external_attr >> 16 & 0o111, "Audio monitor is not executable")
        monitor_hash = hashlib.sha256(archive.read(mon)).hexdigest().encode()
        for name in ("Stage.zsh", "Uninstall.command", "Update Monitor.command"):
            script = archive.read(kit + name)
            check(monitor_hash in script and b"@MONITOR@" not in script,
                  f"{name} must verify the bundled audio monitor")
        session = archive.getinfo(kit + gm + "Payload/Live Session.app/Contents/MacOS/Session")
        check(session.external_attr >> 16 & 0o111, "Game Mode session is not executable")
        digest = hashlib.sha256(archive.read(session)).hexdigest().encode()
        setup = archive.read(kit + gm + "Payload/Setup.zsh")
        check(digest in setup and b"@SESSION@" not in setup, "Game Mode session digest differs from setup")
        for entry in (session, guard):
            check(b"--during-live-ready" in archive.read(entry), "Session readiness protocol missing")
        observer = archive.getinfo(kit + gm + "Payload/Watcher")
        for entry in (archive.read(kit+"Switch.command"), archive.read(observer)):
            check(b"--live-support" in entry, "Missing Sonoma Live compatibility check")
        check(observer.external_attr >> 16 & 0o111, "Game Mode observer is not executable")
        panel_image = archive.read("Headphone Relay.app/Contents/MacOS/LiveAirPodsSetup")
        titles = ("Operating Mode", "Automatic", "Ableton Only", "Universal Only", "Set Up Ableton")
        check(all(t.encode() in panel_image and t in readme for t in titles),
              "Missing a mode, optional Ableton setup or its documentation")
        check(b"Universal*" not in panel_image and b"Requires BlackHole 2ch" not in panel_image,
              "Unexpected legacy control or mandatory driver prompt")
        check(b"$action == native" in setup and b"Setup.zsh\" native" in archive.read(kit+"Switch.command"),
              "Missing native setup path")
        check(all(b"live-audio-gm.manual" in code for code in (panel_image, archive.read(observer))),
              "Panel and observer must both implement the manual request")
        check(b" exclusive=" in archive.read(mon) and b" exclusive=" in archive.read(observer),
              "Missing shared playback confirmation")
        check(all(b" strike=" in archive.read(entry) for entry in (mon, observer)),
              "Missing short-note confirmation")
        digest = hashlib.sha256(archive.read(observer)).hexdigest().encode()
        for name in ("Switch.command", gm + "Payload/Setup.zsh", gm + "Check Latency.command"):
            script = archive.read(kit + name)
            check(digest in script and b"@WATCHER@" not in script,
                  f"{name} must verify the bundled Game Mode observer")
    check("Lower latency active" in readme and "Standard audio" in readme and "**Off**" in readme,
          "Document the automatic route, fallback and exit")
    ui = read("Kit/Components/Source/Launcher.c")
    check("automatic_due()" in ui and "lowerRow(modes)" in ui and "choiceRows(menu)" in ui and "latency_ready()" in ui,
          "Automatic activation and verified status must be available")
    check(r"\\n" not in ui and '"Hide Banners…")==1001' in ui,
          "Check onboarding line breaks and require an explicit banner action")
    for title in ("Test Lower Latency", "End Latency Test", "Latency test ended"):
        check(all(title not in text for text in (ui, readme, read("Kit/Guide.txt"))),
              "Remove stale instructions and controls")
print(f"Verified release channel {channel}")
label = "Stable" if channel == "main" else "Experimental"
check(panel.get("HRReleaseChannel") == label, "Incorrect channel on the main window")
check(f"build {panel['CFBundleVersion']}" in readme, "Build number missing from the README")
launcher = read("Kit/Components/Source/Launcher.c")
for marker in ('infoValue("CFBundleShortVersionString")', 'infoValue("CFBundleVersion")',
               'infoValue("HRReleaseChannel")', "versionButton(host)", "aboutItem(sub)",
               "aboutItem(menu)", "orderFrontStandardAboutPanelWithOptions:"):
    check(marker in launcher, f"Keep the installation identity visible via {marker}")
print(f"Verified About, {label} {release} build {panel['CFBundleVersion']}")
