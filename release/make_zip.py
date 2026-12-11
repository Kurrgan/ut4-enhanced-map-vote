"""Pack the built plugin, the player README and the map thumbnails into build/release/EnhancedMapVote-<version>.zip.

  python -B release/make_zip.py        (after the build; output stays in the git-ignored build/)

Thumbnails are every PNG in build/thumbnails/. Make them first:
  python -B -I tools/extract_thumbnails.py <folder-with-map-paks> --out build/thumbnails
Everything goes under EnhancedMapVote/, so a player extracts the one zip into UnrealTournament/Plugins.
"""
import hashlib
import json
import os
import struct
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STAGE = os.path.join(ROOT, 'build', 'stage', 'EnhancedMapVote')
THUMBNAILS = os.path.join(ROOT, 'build', 'thumbnails')
ICONS = ('Star.png', 'StarOutline.png')  # made by tools/make_icons.py
DLL = 'Binaries/Win64/UE4-EnhancedMapVote-Win64-Shipping.dll'


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def thumbnails():
    """[(file name, bytes)] of build/thumbnails/*.png. Stops on one the plugin would refuse for its size."""
    if not os.path.isdir(THUMBNAILS):
        return []
    found = []
    for name in sorted(os.listdir(THUMBNAILS), key=str.lower):
        if not name.lower().endswith('.png'):
            continue
        data = read(os.path.join(THUMBNAILS, name))
        # the limits of the plugin's ThumbnailRules.h
        width, height = struct.unpack('>II', data[16:24]) if data[:8] == b'\x89PNG\r\n\x1a\n' else (0, 0)
        if not (0 < width <= 1024 and 0 < height <= 1024 and len(data) <= 4 * 1024 * 1024):
            raise SystemExit('thumbnail the plugin would not use: %s' % name)
        found.append((name, data))
    return found


def main():
    uplugin = read(os.path.join(STAGE, 'EnhancedMapVote.uplugin'))
    version = json.loads(uplugin.decode('utf-8-sig'))['VersionName']
    dll = read(os.path.join(STAGE, DLL))
    dll_sha = hashlib.sha256(dll).hexdigest().upper()
    readme = read(os.path.join(ROOT, 'release', 'README.txt')).decode('utf-8')
    assert '@DLL_SHA256@' in readme
    readme = readme.replace('@DLL_SHA256@', dll_sha).replace('\r\n', '\n').replace('\n', '\r\n')
    out = os.path.join(ROOT, 'build', 'release', 'EnhancedMapVote-%s.zip' % version)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('EnhancedMapVote/EnhancedMapVote.uplugin', uplugin)
        z.writestr('EnhancedMapVote/' + DLL, dll)
        z.writestr('EnhancedMapVote/README.txt', readme.encode('utf-8'))
        for name in ICONS:
            z.writestr('EnhancedMapVote/Icons/' + name, read(os.path.join(ROOT, 'EnhancedMapVote', 'Icons', name)))
        pictures = thumbnails()
        for name, data in pictures:
            z.writestr('EnhancedMapVote/Thumbnails/' + name, data)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None
        for i in z.infolist():
            if not i.filename.startswith('EnhancedMapVote/Thumbnails/'):
                print('%9d  %s' % (i.file_size, i.filename))
    if pictures:
        print('%9d  %d thumbnails in EnhancedMapVote/Thumbnails/' % (sum(len(d) for _, d in pictures), len(pictures)))
    else:
        print('WARNING: no thumbnails in build/thumbnails/, the zip has none')
    print('dll sha256', dll_sha)
    print('zip sha256', hashlib.sha256(read(out)).hexdigest().upper())
    print(out)


if __name__ == '__main__':
    main()
