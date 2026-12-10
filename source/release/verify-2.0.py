"""Offline validation of release payloads; never accesses a clock or signing key."""
import hashlib
import gzip
import json
import re
import zipfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
release=ROOT/'releases/2.0'
public=ROOT/'publish/BallClock'
sha=lambda data:hashlib.sha256(data).hexdigest()

def sums(folder,file):
    for line in file.read_text(encoding='ascii').splitlines():
        digest,name=line.split('  ',1)
        assert sha((folder/name).read_bytes())==digest,name+' checksum mismatch'

sums(release,release/'SHA256SUMS.txt')
sums(public,public/'SHA256SUMS.txt')
with zipfile.ZipFile(release/'BallClock-2.0.apk') as apk:
    assert apk.testzip() is None
    assert apk.read('assets/mobile.html')==(ROOT/'source/android/assets/mobile.html').read_bytes()
with zipfile.ZipFile(release/'BallClock-PC-2.0-Windows-x64.zip') as archive:
    assert archive.testzip() is None
    names=archive.namelist()
    for required in ['launcher.exe','qt_app/BallClockController.exe','qt_app/clockengine.dll','qt_app/Qt6Core.dll','qt_app/Qt6Widgets.dll','qt_app/Qt6Network.dll','qt_app/platforms/qwindows.dll','AP-SECURITY.md','LICENSES.md','licenses/ArduinoJson-MIT.txt']:
        assert required in names,required
    for name in names:
        low=name.lower()
        assert not any(part in low.split('/') for part in ['backups','android-signing','.git','.pio']),name
        assert not low.endswith(('.p12','.jks','.keystore','.key','.pfx')),name
    for name in ['launcher.exe','qt_app/BallClockController.exe','qt_app/clockengine.dll']:
        assert archive.read(name)==(public/name).read_bytes(),name+' differs from published snapshot'
firmware=(release/'BallClock-ESP8266-2.0.bin').read_bytes()
assert firmware[0]==0xe9 and len(firmware)<1044464,'Not a bounded ESP8266 application BIN'
assert firmware==(public/'firmware/firmware.bin').read_bytes()
header=(ROOT/'firmware/src/webpage.h').read_text(encoding='utf-8')
page=bytes(int(value,16) for value in re.findall(r'0x([0-9a-fA-F]{2})',header))
assert gzip.decompress(page)==(ROOT/'source/android/assets/mobile.html').read_bytes()
assert page in firmware,'Compiled firmware embeds a different mobile page'
for directory in ['source','firmware/src','firmware/test','firmware/tools','api']:
    for file in (ROOT/directory).rglob('*'):
        if not file.is_file() or '__pycache__' in file.parts or file.suffix=='.pyc':continue
        assert file.read_bytes()==(public/file.relative_to(ROOT)).read_bytes(),str(file.relative_to(ROOT))+' source snapshot differs'
assert (ROOT/'android/BallClock-2.0.apk').read_bytes()==(public/'BallClock-2.0.apk').read_bytes()==(release/'BallClock-2.0.apk').read_bytes()
record=json.loads((public/'docs/apk-manifest.json').read_text(encoding='utf-8'))[-1]
assert record['version']=='2.0' and record['versionCode']==12 and record['sha256']==sha((release/'BallClock-2.0.apk').read_bytes())
assert record['bytes']==len((release/'BallClock-2.0.apk').read_bytes())
print('PASS: all release/repository checksums, exact APK/firmware embedded HTML, complete source snapshot, APK/ZIP CRC, Windows runtime/licenses, no private ZIP artifacts, matching public binaries and APK history.')
