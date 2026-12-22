"""Produce a single offset-zero image for the stock esp32dev partition layout."""
from pathlib import Path
from hashlib import sha256
import json, os

def merge(parts):
    image = bytearray()
    for offset, data in parts:
        if not data or offset < len(image):
            raise ValueError("Missing or overlapping segment")
        image.extend(b'\xff' * (offset - len(image)))
        image.extend(data)
    if len(image) > 0x150000:
        raise ValueError("Application exceeds the default app0 partition")
    return image

def package():
    build = Path(".pio/build/dual")
    core = Path(os.environ.get("PLATFORMIO_CORE_DIR",Path.home()/".platformio"))
    ota = core/"packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
    parts = [(0x1000, (build/"bootloader.bin").read_bytes()),
             (0x8000, (build/"partitions.bin").read_bytes()),
             (0xe000, ota.read_bytes()),
             (0x10000, (build/"firmware.bin").read_bytes())]
    for offset, segment in (parts[0],parts[3]):
        if segment[0]!=0xe9 or segment[12:14]!=bytes(2):
            raise ValueError(f"Invalid ESP32 image at {offset:#x}")
    if parts[1][1][:2]!=b'\xaa\x50':
        raise ValueError("Unexpected partition format")
    image=merge(parts)
    for offset,segment in parts:
        assert image[offset:offset+len(segment)]==segment
    dest=Path("dist")
    dest.mkdir(exist_ok=True)
    name="CYD-Diagnostics-v0.1.2-factory.bin"
    (dest/name).write_bytes(image)
    digest=sha256((dest/name).read_bytes()).hexdigest()
    (dest/"SHA256SUMS.txt").write_text(f"{digest}  {name}\n")
    entry=dict(name="CYD Diagnostics",board="ESP32-2432S028 dual USB",version="0.1.2",
               chip="ESP32",file=name,sha256=digest,notes="Merged 4 MB board factory build. Tap BOOT to advance.")
    (dest/"catalog.json").write_text(json.dumps([entry],indent=2)+"\n")
    print(name,len(image),digest)
if __name__=="__main__":
    package()
