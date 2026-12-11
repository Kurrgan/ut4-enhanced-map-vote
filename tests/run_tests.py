"""Build and run the offline tests of Rules.h and ThumbnailRules.h. No game needed.

  python -B tests/run_tests.py [thumbnail.png ...]     (the named pictures must pass the plugin's PNG check)

Same compiler as the plugin build (VS2015 toolset, Windows 8.1 SDK). Output stays in the git-ignored build/tests/.
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VCVARS = r'C:\Program Files (x86)\Microsoft Visual Studio 14.0\VC\vcvarsall.bat'


def main():
    out = os.path.join(ROOT, 'build', 'tests')
    os.makedirs(out, exist_ok=True)
    source = os.path.join(ROOT, 'tests', 'RulesTest.cpp')
    include = os.path.join(ROOT, 'EnhancedMapVote', 'Source', 'EnhancedMapVote', 'Private')
    exe = os.path.join(out, 'RulesTest.exe')
    bat = os.path.join(out, 'build.bat')
    with open(bat, 'w', encoding='utf-8', newline='') as f:
        f.write('@echo off\r\ncall "%s" amd64 8.1 >nul\r\nif errorlevel 1 exit /b 1\r\n' % VCVARS)
        f.write('cl /nologo /EHsc /W4 /WX /I"%s" /Fo"%s\\\\" /Fe"%s" "%s"\r\nif errorlevel 1 exit /b 1\r\n'
                % (include, out, exe, source))
    if subprocess.call(['cmd', '/c', bat]):
        sys.exit('test build failed')
    sys.exit(subprocess.call([exe] + sys.argv[1:]))


if __name__ == '__main__':
    main()
