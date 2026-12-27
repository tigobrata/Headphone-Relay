"""Check published app versions and download integrity without installing anything."""
from pathlib import Path
import ast, hashlib, plistlib, zipfile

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
    check(f"Release {release} " in read(name), f"Check release label in {name}")
    check(f"\x60{name}\x60 | {version(data)[0]} | {version(data)[1]} |" in read("RELEASE.md"),
          f"Check the component table for {key}")
readme = read("README.md")
if "Universal" not in package.name:
    check("/tree/experimental-universal" in readme and "Headphone-Relay-Universal-" in readme,
          "Link the experimental branch and download")
print(f"Verified {release}, four bundle versions, uninstaller, download checksum and release documentation")
