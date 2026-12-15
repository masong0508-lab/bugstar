"""Make user downloads from the five retail artifacts selected for the draft."""
from pathlib import Path
from hashlib import sha256
import shutil
import tarfile
from zipfile import ZipFile, ZIP_DEFLATED

out = Path('downloads')
out.mkdir(exist_ok=True)
files = {
    "BugStar.gba": "gba/bugstar.gba",
    "BugStar.gbc": "gbc/bugstar.gbc",
    "BugStar-Android.apk": "android/bugstar-*-universal-debug.apk",
    "BugStar-Android-arm64.apk": "arm/bugstar-*-arm64-v8a-debug.apk",
    "BugStar-Windows-x64.zip": "windows/BUGSTAR-PC-windows64.zip",
    "BugStar-Linux-x64.tar.gz": "linux/BUGSTAR-PC-linux64.tar.gz",
}
for name, pattern in files.items():
    src, = Path("builds").glob(pattern)
    assert src.is_file() and not src.is_symlink()
    shutil.copyfile(src, out / name)

gba = (out/"BugStar.gba").read_bytes()
gbc = (out/"BugStar.gbc").read_bytes()
assert gba[160:167] == b'BUGSTAR' and gba[178] == 0x96 and not (sum(gba[160:190])+25)%256
assert b'SRAM_V114' in gba and len(gba) <= 32*1024*1024
assert gbc[0x134:0x13b] == b'BUGSTAR' and len(gbc) == 8388608
assert (sum(gbc[:334])+sum(gbc[336:]))%65536 == int.from_bytes(gbc[334:336], 'big')
assert (sum(gbc[308:334])+25)%256 == 0
with ZipFile(out/'BugStar-Windows-x64.zip') as z:
    assert z.testzip() is None
    assert all('BUGSTAR-PC-windows64/'+f in z.namelist() for f in ('BUGSTAR.exe', 'SDL2.dll','portable.txt'))
    assert not any(p.lower().endswith('.sav') for p in z.namelist())
with tarfile.open(out/'BugStar-Linux-x64.tar.gz') as z:
    assert z.getmember('BUGSTAR-PC-linux64/BUGSTAR').mode & 0o111
    assert 'BUGSTAR-PC-linux64/lib/libSDL2-2.0.so.0' in z.getnames()
    assert not any(p.lower().endswith('.sav') for p in z.getnames())
with ZipFile(out/'BugStar-Android.apk') as z, ZipFile(out/'BugStar-Android-arm64.apk') as arm:
    assert z.testzip() is None and arm.testzip() is None
    for cpu in ['arm64-v8a','armeabi-v7a','x86','x86_64']:
        assert 'lib/'+cpu+'/libmain.so' in z.namelist()
    for lib in ['libmain.so','libSDL2.so']:
        p='lib/arm64-v8a/'+lib
        assert arm.read(p)==z.read(p)

roms={'GBA/BugStar.gba':gba,'GBC/BugStar.gbc':gbc}
guide="""BUG STAR  /  Cartridge guide

Extract the archive and choose the ROM for your system.
GBA/BugStar.gba runs on Game Boy Advance. It was checked with mGBA.
GBC/BugStar.gbc needs Game Boy Color with MBC5 and 32 KiB battery RAM.
It was checked with PyBoy. Rumble is optional.

Keep the cartridges in separate folders. If your emulator stores all saves
in one folder, use distinct basenames. Back up existing battery saves before
updating. Keep the previous basename on each system to reuse your save.
Continue from an in-game save. Emulator snapshots can be build-specific.
GBA and GBC progress use separate formats.
"""
def sums(paths):
    return ''.join(sha256(data).hexdigest()+'  '+name+'\n' for name,data in paths.items())
with ZipFile(out/'BugStar-ROM-Set.zip','w',ZIP_DEFLATED) as z:
    for name,data in roms.items():
        z.writestr(name,data)
    z.writestr('README.txt',guide)
    z.writestr('SHA256SUMS.txt',sums(roms))
guide+="""
Android  /  Install BugStar-Android.apk. The smaller ARM64 download is
optional and contains the same game for compatible phones. Choose one.
This is a signed debug build. A different signing certificate can prevent
an in-place update. Export your save before replacing a prior installation.

Windows  /  Extract the Windows ZIP and run BUGSTAR.exe beside SDL2.dll.
Linux    /  Extract the Linux tar.gz and launch ./BUGSTAR in its directory.
Keep library files and the data directory together in a writable location.
Copy your old data folder into the extracted game before starting.

Move with the arrows or WASD. X or Space is A and Z or K is B.
Enter is Start. Tab is Select. Q and E are the shoulder buttons.
Esc opens settings and controls. F11 toggles fullscreen.
"""
bundle={name:(out/name).read_bytes() for name in files if not name.endswith('-arm64.apk') and not name.endswith(('.gbc','.gba'))}
with ZipFile(out/'BugStar-All-Ports.zip','w',ZIP_DEFLATED) as z:
    for name,data in {**roms,**bundle}.items():
        z.writestr(name,data)
    z.writestr('README.txt',guide)
    z.writestr('SHA256SUMS.txt',sums({**roms,**bundle}))
for f in out.glob('*.zip'):
    with ZipFile(f) as z:
        assert z.testzip() is None
(out/'SHA256SUMS.txt').write_text(sums({f.name:f.read_bytes() for f in sorted(out.iterdir()) if f.name!='SHA256SUMS.txt'}))
print((out/'SHA256SUMS.txt').read_text())
