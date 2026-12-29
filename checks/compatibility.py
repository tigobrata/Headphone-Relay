"""Audit the minimum OS for every signed product, including nested Mach-O slices."""
from pathlib import Path
import plistlib
import struct
import sys
import zipfile


def minimums(image):
    if image[:4] == b"\xca\xfe\xba\xbe":
        count, = struct.unpack_from(">I", image, 4)
        if count != 2:
            raise ValueError("unexpected universal architecture count")
        for i in range(count):
            cpu, _, offset, size, _ = struct.unpack_from(">5I", image, 8 + 20*i)
            if offset + size > len(image):
                raise ValueError("truncated slice")
            (actual, version), = minimums(image[offset:offset+size])
            if cpu != actual:
                raise ValueError("architecture mismatch")
            yield actual, version
        return
    magic, cpu, subtype, kind, count, size = struct.unpack_from("<6I", image)
    if magic != 0xfeedfacf or kind != 2 or cpu not in (0x100000c, 0x1000007):
        raise ValueError("unexpected Mach-O image")
    if cpu == 0x100000c and subtype & 0x00ffffff:
        raise ValueError("expected baseline arm64")
    offset = 32
    versions = []
    for _ in range(count):
        command, length = struct.unpack_from("<2I", image, offset)
        if length < 8 or offset + length > 32 + size:
            raise ValueError("invalid load command")
        if command == 0x32:  # LC_BUILD_VERSION
            platform, minimum = struct.unpack_from("<2I", image, offset + 8)
            if platform != 1:
                raise ValueError("expected a macOS executable")
            versions.append(minimum)
        offset += length
    if offset != 32 + size or len(versions) != 1:
        raise ValueError("missing or duplicate macOS target")
    yield cpu, versions[0]


def check_archive(archive):
    problems = []
    bundles, tools, slices = 0, 0, 0
    for name in archive.namelist():
        if name.endswith(".app/Contents/Info.plist"):
            bundles += 1
            info = plistlib.loads(archive.read(name))
            if info.get("LSMinimumSystemVersion") != "14.0":
                problems.append(info["CFBundleName"] + " minimum is not 14.0")
        data = archive.read(name)
        if data[:4] not in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
            continue
        tools += 1
        images = list(minimums(data))
        slices += len(images)
        if not any(cpu == 0x100000c for cpu, _ in images):
            problems.append(f"missing arm64 image in {name}")
        for cpu, version in images:
            if version != 14 << 16:
                problems.append(f"{Path(name).name} targets {version >> 16}.{version >> 8 & 255}")
    if (bundles, tools, slices) != (5, 8, 11):
        problems.append(f"unexpected package inventory {bundles}, {tools}, {slices}")
    if problems:
        raise SystemExit("\n".join(problems))
    print(f"macOS 14.0 deployment verified in {bundles} app bundles and {slices} slices of {tools} executables")


if __name__ == "__main__":
    with zipfile.ZipFile(sys.argv[1]) as archive:
        check_archive(archive)
