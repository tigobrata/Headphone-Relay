"""Package a native companion for exactly one built and signed app. No installation."""
import hashlib
import json
from pathlib import Path
import plistlib
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
NAMES = {"local.headphonerelay.panel": "Headphone Relay",
         "local.headphonerelay.universal": "Headphone Relay Universal"}


def require(ok, why):
    if not ok:
        raise ValueError(why)


def verify(app):
    subprocess.run(["/usr/bin/codesign", "--verify", "--strict", "--deep",
                    "--all-architectures", app], check=True)


def inventory(app):
    entries = []
    for path in sorted(app.rglob("*")):
        s = path.lstat()
        name = path.relative_to(app).as_posix()
        require(name.isascii() and all(32 <= ord(c) < 127 for c in name), "Unsupported filename")
        if stat.S_ISDIR(s.st_mode):
            require(any(path.iterdir()), "Empty directory in bundle")
            entries.append((name, -1, 0, bytes(32)))
        else:
            require(stat.S_ISREG(s.st_mode) and s.st_nlink == 1 and
                    0 <= s.st_size < 16777216 and not s.st_mode & 0o022, "Unexpected file")
            entries.append((name, s.st_size, s.st_mode & 0o111, hashlib.sha256(path.read_bytes()).digest()))
    return entries


def header(app, work):
    verify(app)
    info = plistlib.loads((app / "Contents/Info.plist").read_bytes())
    ident = info["CFBundleIdentifier"]
    name = NAMES[ident]
    require(app.name == name + ".app" and not app.is_symlink(), "Unexpected app")
    require((app / "Contents/Resources/Kit/Components/Uninstall.command").is_file(), "Missing removal script")
    rows = inventory(app)
    items = ["#define PRODUCT " + json.dumps(name), "#define APP_ID " + json.dumps(ident),
             "#define NITEMS " + str(len(rows)),
             "static const struct {const char *name; long size; unsigned executable; unsigned char sum[32];} manifest[NITEMS]={"]
    for file, size, mode, digest in rows:
        items.append("{%s,%d,%d,{%s}}," % (json.dumps(file), size, mode, ",".join(map(str, digest))))
    (work / "package.h").write_text("\n".join(items + ["};", ""]), encoding="ascii")
    for leaf in ("native.h", "uninstall.c"):
        shutil.copyfile(HERE / leaf, work / leaf)
    return name, info, rows


def build(app, output, compiler=None):
    if output.exists() or output.is_symlink():
        raise FileExistsError(output)
    with tempfile.TemporaryDirectory(dir=output.parent) as folder:
        work = Path(folder)
        name, info, app_rows = header(app, work)
        companion = work / ("Uninstall " + name + ".app")
        exe = companion / "Contents/MacOS/Uninstall"
        exe.parent.mkdir(parents=True)
        meta = {k: info[k] for k in ("CFBundleShortVersionString", "CFBundleVersion",
                                     "LSMinimumSystemVersion", "CFBundlePackageType")}
        meta.update(CFBundleName="Uninstall " + name, CFBundleDisplayName="Uninstall " + name,
                    CFBundleIdentifier=info["CFBundleIdentifier"] + ".uninstall",
                    CFBundleExecutable="Uninstall", NSHighResolutionCapable=True)
        (companion / "Contents/Info.plist").write_bytes(plistlib.dumps(meta))
        minimum = meta["LSMinimumSystemVersion"]
        require(minimum == "14.0", "Unexpected deployment target")
        if compiler:
            compiler(work / "uninstall.c", exe, "arm64", minimum)
        else:
            subprocess.run(["/usr/bin/xcrun", "--sdk", "macosx", "clang", "-O2", "-g0",
                            "-arch", "arm64", "-mmacosx-version-min=" + minimum, "-std=gnu11",
                            "-fstack-protector-strong", work / "uninstall.c", "-o", exe], check=True)
        subprocess.run(["/usr/bin/codesign", "--force", "--sign", "-", "--options", "runtime",
                        "--timestamp=none", companion], check=True)
        verify(companion)
        verify(app)
        require(app_rows == inventory(app), "Main app changed while building companion")
        with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as package:
            for bundle, rows in ((app, app_rows), (companion, inventory(companion))):
                for file, size, mode, digest in rows:
                    if size < 0:
                        continue
                    data = (bundle / file).read_bytes()
                    require(hashlib.sha256(data).digest() == digest, "Bundle changed")
                    member = zipfile.ZipInfo(bundle.name + "/" + file, date_time=(2026, 12, 27, 12, 0, 0))
                    member.create_system = 3
                    member.external_attr = (stat.S_IFREG | 0o644 | mode) << 16
                    package.writestr(member, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("Usage: package.py /path/to/Headphone\\ Relay.app /path/to/new.zip")
    build(Path(sys.argv[1]).absolute(), Path(sys.argv[2]).absolute())
