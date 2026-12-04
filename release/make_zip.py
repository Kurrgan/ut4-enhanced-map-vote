"""Pack the built plugin and the player README into build/release/EnhancedMapVote-<version>.zip.

  python -B release/make_zip.py        (after the build; output stays in the git-ignored build/)
"""
import hashlib
import json
import os
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STAGE = os.path.join(ROOT, 'build', 'stage', 'EnhancedMapVote')
DLL = 'Binaries/Win64/UE4-EnhancedMapVote-Win64-Shipping.dll'


def read(path):
    with open(path, 'rb') as f:
        return f.read()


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
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None
        for i in z.infolist():
            print('%9d  %s' % (i.file_size, i.filename))
    print('dll sha256', dll_sha)
    print('zip sha256', hashlib.sha256(read(out)).hexdigest().upper())
    print(out)


if __name__ == '__main__':
    main()
