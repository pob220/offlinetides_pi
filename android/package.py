"""Create the ARM64 OpenCPN import archive and matching catalogue XML."""
import argparse
import gzip
import hashlib
import io
from pathlib import Path
import re
import tarfile
from xml.etree import ElementTree as ET

parser = argparse.ArgumentParser()
parser.add_argument("build", type=Path)
parser.add_argument("zoneinfo", type=Path, help="Directory of compiled IANA TZif files")
args = parser.parse_args()
source = Path(__file__).resolve().parents[1]
cmake = (source / "CMakeLists.txt").read_text()
version = ".".join(re.search(r'set\(VERSION_' + key + r' "(\d+)"\)', cmake)[1]
                   for key in ["MAJOR", "MINOR", "PATCH", "TWEAK"])
lib = "libofflinetides_pi.so"
binary = (args.build / lib).read_bytes()
if binary[:5] != b"\x7fELF\x02" or int.from_bytes(binary[18:20], "little") != 183:
    raise ValueError("Expected an AArch64 shared library")
if any(pattern in binary for pattern in [b"/home/", b"/storage/emulated", b"org.opencpn.opencpn.dev"]):
    raise ValueError("Found a machine-specific path in the library")

name = f"offlinetides_pi-{version}-android-arm64-16-android-arm64"
repo = "https://github.com/pob220/offlinetides_pi"
package = args.build / (name + ".tar.gz")
plugin = ET.Element("plugin", version="1")
for key, value in [
    ("name", "OfflineTides"), ("version", version), ("release", "0"),
    ("summary", "Offline tidal-height forecasts from authenticated .xtdt packages."),
    ("api-version", "1.21"), ("open-source", "yes"), ("author", "Paul (pob220)"),
    ("source", repo), ("description", "Predict tidal heights at a chart position, "
    "waypoint or coordinates. Download the separate global data archive from the "
    "release page, extract it and open the .xtdt file in OfflineTides. Check the "
    "vertical datum and use official tide tables for navigation."),
    ("target", "android-arm64"), ("build-target", "android"),
    ("target-version", "16"), ("target-arch", "arm64"),
    ("tarball-url", f"{repo}/releases/download/v{version}/{package.name}")
]:
    ET.SubElement(plugin, key).text = value


def metadata():
    ET.indent(plugin)
    return ET.tostring(plugin, encoding="utf-8", xml_declaration=True) + b"\n"


def add(archive, path, data, mode=0o644):
    item = tarfile.TarInfo(path)
    item.size = len(data)
    item.mode = mode
    archive.addfile(item, io.BytesIO(data))


zones = {}
for path in sorted(args.zoneinfo.rglob("*")):
    rel = path.relative_to(args.zoneinfo)
    if rel.parts[0] in {"right", "posix", "localtime"} or not path.is_file():
        continue
    if not path.resolve().is_relative_to(args.zoneinfo.resolve()):
        continue
    data = path.read_bytes()
    if data.startswith(b"TZif"):
        zones[rel.as_posix()] = data
if len(zones) < 500 or not {"Europe/London", "UTC", "Pacific/Auckland"} <= zones.keys():
    raise ValueError("Incomplete IANA database")

with package.open("wb") as out, gzip.GzipFile(filename="", fileobj=out, mode="wb", mtime=0) as gz:
    with tarfile.open(fileobj=gz, mode="w") as archive:
        add(archive, "metadata.xml", metadata())
        add(archive, "offlinetides/lib/opencpn/" + lib, binary, 0o755)
        data_dir = "offlinetides/share/opencpn/plugins/offlinetides_pi/data/"
        add(archive, data_dir + "THIRD_PARTY.txt", (source / "android/THIRD_PARTY.txt").read_bytes())
        prefix = data_dir + "zoneinfo/"
        for zone, data in zones.items():
            add(archive, prefix + zone, data)

checksum = hashlib.sha256(package.read_bytes()).hexdigest()
ET.SubElement(plugin, "tarball-checksum").text = checksum
ET.SubElement(plugin, "info-url").text = f"{repo}/releases/tag/v{version}"
(args.build / (name + ".xml")).write_bytes(metadata())
print(checksum, package.name, len(zones), "time zones")
