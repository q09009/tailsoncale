#!/usr/bin/env python3
"""Set the TailSONcale version everywhere it is hard-coded.

Usage:  python scripts/set_version.py 0.4.0
        python scripts/set_version.py --check

Android versionCode is derived as major*10000 + minor*100 + patch so every
release installs over the previous one (stores compare versionCode).
"""
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# (path, regex, replacement template). Templates use {v}, {code}, {hex}.
TARGETS = [
    ("CMakeLists.txt", r"(project\(SonoBus VERSION )[0-9.]+(\))", r"\g<1>{v}\g<2>"),
    ("CMakeLists.txt", r"(set\(BUILDVERSION )[0-9]+(\))", r"\g<1>{code}\g<2>"),
    ("mobile/SonoBusMobile.jucer", r'(pluginDesc="[^"]*" version=")[0-9.]+(")', r"\g<1>{v}\g<2>"),
    ("mobile/SonoBusMobile.jucer", r'(androidVersionCode=")[0-9]+(")', r"\g<1>{code}\g<2>"),
    ("mobile/Builds/Android/app/src/main/AndroidManifest.xml", r'(android:versionCode=")[0-9]+(")', r"\g<1>{code}\g<2>"),
    ("mobile/Builds/Android/app/src/main/AndroidManifest.xml", r'(android:versionName=")[0-9.]+(")', r"\g<1>{v}\g<2>"),
    ("mobile/Builds/Android/app/CMakeLists.txt", r"(-DJUCE_APP_VERSION=)[0-9.]+", r"\g<1>{v}"),
    ("mobile/Builds/Android/app/CMakeLists.txt", r"(-DJUCE_APP_VERSION_HEX=)0x[0-9a-fA-F]+", r"\g<1>{hex}"),
    ("mobile/JuceLibraryCode/JuceHeader.h", r'(versionString\s+= ")[0-9.]+(")', r"\g<1>{v}\g<2>"),
    ("mobile/JuceLibraryCode/JuceHeader.h", r"(versionNumber\s+= )0x[0-9a-fA-F]+", r"\g<1>{hex}"),
    ("mobile/JuceLibraryCode/JucePluginDefines.h", r"(#define JucePlugin_Version\s+)[0-9.]+", r"\g<1>{v}"),
    ("mobile/JuceLibraryCode/JucePluginDefines.h", r"(#define JucePlugin_VersionCode\s+)0x[0-9a-fA-F]+", r"\g<1>{hex}"),
    ("mobile/JuceLibraryCode/JucePluginDefines.h", r'(#define JucePlugin_VersionString\s+")[0-9.]+(")', r"\g<1>{v}\g<2>"),
]


def parse(v):
    m = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", v)
    if not m:
        sys.exit("version must be MAJOR.MINOR.PATCH, got %r" % v)
    major, minor, patch = (int(x) for x in m.groups())
    if minor > 99 or patch > 99:
        sys.exit("minor and patch must be <= 99")
    return {
        "v": v,
        "code": str(major * 10000 + minor * 100 + patch),
        "hex": "0x%x" % ((major << 16) | (minor << 8) | patch),
    }


def run(values):
    found = []
    for rel, pattern, template in TARGETS:
        path = os.path.join(ROOT, *rel.split("/"))
        with io.open(path, encoding="utf-8", newline="") as f:
            text = f.read()
        if not re.search(pattern, text):
            sys.exit("pattern not found in %s: %s" % (rel, pattern))
        if values is None:
            found.extend((rel, m.group(0)) for m in re.finditer(pattern, text))
            continue
        new = re.sub(pattern, template.format(**values), text)
        if new != text:
            with io.open(path, "w", encoding="utf-8", newline="") as f:
                f.write(new)
    return found


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    if sys.argv[1] == "--check":
        for rel, s in run(None):
            print("%s: %s" % (rel, s))
    else:
        vals = parse(sys.argv[1])
        run(vals)
        print("version %(v)s  versionCode %(code)s  hex %(hex)s" % vals)
