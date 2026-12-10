"""Read-only full flash backup in bounded transfers for unreliable USB links."""
import datetime
import hashlib
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parents[2]
tool = pathlib.Path(sys.executable).parent.parent / "platformio/packages/tool-esptoolpy/esptool.py"
stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
dest = root / "backups" / ("before-internet-chunks-" + stamp)
dest.mkdir()
parts = []
for offset in range(0, 0x400000, 0x80000):
    part = dest / f"{offset:06x}.bin"
    for attempt in range(3):
        completed = subprocess.run([sys.executable, str(tool), "--port", "COM5", "--baud", "115200", "read_flash", hex(offset), "0x80000", str(part)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=100)
        (dest / f"{offset:06x}-{attempt}.log").write_bytes(completed.stdout)
        if completed.returncode == 0 and part.stat().st_size == 0x80000:
            break
    else:
        raise RuntimeError(f"Backup failed at {offset:#x}; no firmware was written")
    parts.append(part.read_bytes())
    print(f"Backed up {(offset+0x80000)//1024}/4096 KiB", flush=True)
full = b"".join(parts)
output = dest / "full-flash.bin"
output.write_bytes(full)
print(str(output), hashlib.sha256(full).hexdigest(), flush=True)
