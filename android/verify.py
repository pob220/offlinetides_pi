"""Check the catalogue metadata, payload, and ELF layout of an OfflineTides archive."""
import hashlib
import struct
import sys
import tarfile
from pathlib import Path
from xml.etree import ElementTree as ET


def require(ok, message):
    if not ok:
        raise ValueError(message)


package = Path(sys.argv[1])
metadata = ET.parse(package.with_name(package.name.removesuffix(".tar.gz") + ".xml")).getroot()
digest = hashlib.sha256(package.read_bytes()).hexdigest()
require(digest == metadata.findtext("tarball-checksum"), "Bad package checksum")
version = metadata.findtext("version")
url = f"https://github.com/pob220/offlinetides_pi/releases/download/v{version}/{package.name}"
require(metadata.findtext("tarball-url") == url, "Incorrect release URL")
lib = "offlinetides/lib/opencpn/libofflinetides_pi.so"
prefix = "offlinetides/share/opencpn/plugins/offlinetides_pi/data/"
with tarfile.open(package, "r:gz") as archive:
    names = archive.getnames()
    require(len(names) == len(set(names)), "Duplicate member name")
    require(all(m.isfile() and ".." not in Path(m.name).parts for m in archive),
            "Unexpected archive entry")
    require(names[0] == "metadata.xml", "Missing import metadata")
    embedded = ET.fromstring(archive.extractfile(names[0]).read())
    fields = {"name": "OfflineTides", "api-version": "1.21", "target": "android-arm64",
              "target-version": "16", "target-arch": "arm64", "version": version,
              "tarball-url": url}
    for key, value in fields.items():
        require(embedded.findtext(key) == metadata.findtext(key) == value, key)
    binary = archive.extractfile(lib).read()
    extras = set(names) - {"metadata.xml", lib, prefix + "THIRD_PARTY.txt"}
    require(prefix + "zoneinfo/Europe/London" in extras, "Missing time-zone data")
    for path in extras:
        require(path.startswith(prefix + "zoneinfo/") and
                archive.extractfile(path).read(4) == b"TZif", f"Unexpected payload {path}")

require(binary[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", binary, 16) == (3, 183),
        "Expected little-endian ELF64 AArch64 shared object")
offset, = struct.unpack_from("<Q", binary, 32)
stride, count = struct.unpack_from("<HH", binary, 54)
loads = []
for i in range(count):
    kind, flags, filepos, addr, _, size, memsize, alignment = struct.unpack_from(
        "<IIQQQQQQ", binary, offset + i * stride)
    if kind == 1:
        require(alignment >= 16384 and alignment % 16384 == 0 and
                (filepos - addr) % 16384 == 0, "Invalid 16 KiB PT_LOAD layout")
        loads.append(alignment)
require(loads, "Missing load segments")
print(package.name, digest, len(extras), "TZif files", loads)
