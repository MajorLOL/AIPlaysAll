#!/usr/bin/env python3
"""A software bill of materials (SBOM) of the Windows build, as CycloneDX 1.6 JSON.

    sbom.py <build number> <commit> <SHA-256 of the zip> [<output file>]

It lists what goes into AIPlaysAll-Windows.zip: the program itself and the
libraries it is built with or brings along, each with its version, license
and where it comes from, and the SHA-256 of the precompiled files that the
repository keeps (3rdPartyBinaries/SHA256SUMS.txt). The workflow
"aiplaysall-windows.yml" puts it next to the zip on every release
(AIPlaysAll-Windows.sbom.cdx.json).

The versions are read from the files that pin them, so that they cannot drift
from what is built: Qt from the workflow's default, mGBA from
SerialPrograms/cmake/Mgba.cmake, libdatachannel and Mbed TLS from
SerialPrograms/cmake/DataChannel.cmake, esptool and Pokemon Automation's Packages
from the workflow, SDL and nlohmann json from their headers, the rest from
3rdPartyBinaries/SOURCES.md and the folder names. A version that cannot be
found fails the script (exit 1), so that a moved file is noticed instead of
written down wrong.

Files are read with "git show <commit>:<path>" and folders with
"git ls-tree", so the script works in a sparse checkout of the repository.

Left out on purpose: what the build does not carry. The Discord bot (D++) and
the Discord Social SDK (PA_DISCORD_BOT=OFF in the workflow), sdbus-c++ (Linux
only), FFmpeg's headers (the Windows build uses the FFmpeg that comes with
Qt, listed under Qt), and Pokemon Automation's Packages, which the program
downloads at its first start and checks by SHA-256 (listed as an external
reference of the program, not as a component).
"""

import json
import re
import subprocess
import sys
import uuid
from datetime import datetime, timezone

WORKFLOW = ".github/workflows/aiplaysall-windows.yml"


def git(*args):
    return subprocess.run(
        ["git", *args], check=True, capture_output=True, text=True
    ).stdout


def read(commit, path):
    return git("show", "%s:%s" % (commit, path))


def folders(commit, path):
    return [
        line.rsplit("/", 1)[-1]
        for line in git("ls-tree", "--name-only", commit, path + "/").splitlines()
    ]


def find(pattern, text, what):
    match = re.search(pattern, text, re.MULTILINE)
    if not match:
        raise LookupError("the version of %s was not found" % what)
    return match.group(1)


def folder_version(commit, path, prefix, what):
    for name in folders(commit, path):
        if name.startswith(prefix):
            return name[len(prefix):]
    raise LookupError("the folder of %s was not found in %s" % (what, path))


def hashes(commit):
    out = {}
    for line in read(commit, "3rdPartyBinaries/SHA256SUMS.txt").splitlines():
        parts = line.split()
        if len(parts) == 2:
            out[parts[1].lstrip("*")] = parts[0]
    return out


def component(name, version, licenses, purl=None, group=None, files=(), sums=None, description=None, url=None):
    item = {
        "type": "library",
        "bom-ref": re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-") + ("@" + version if version else ""),
        "name": name,
        "licenses": [
            {"expression": licenses} if " " in licenses else {"license": {"id": licenses}}
        ],
    }
    if version:
        item["version"] = version
    if group:
        item["group"] = group
    if description:
        item["description"] = description
    if purl:
        item["purl"] = purl
    if url:
        item["externalReferences"] = [{"type": "website", "url": url}]
    found = [(f, sums[f]) for f in files if sums and f in sums]
    if found:
        item["properties"] = [
            {"name": "aiplaysall:file:%s:sha256" % f, "value": h} for f, h in found
        ]
        if len(found) == 1:
            item["hashes"] = [{"alg": "SHA-256", "content": found[0][1]}]
    return item


def components(commit):
    workflow = read(commit, WORKFLOW)
    sources = read(commit, "3rdPartyBinaries/SOURCES.md")
    sums = hashes(commit)

    def source_version(file_name):
        return find(r"^\|\s*`%s`[^|]*\|[^|]*\|\s*([0-9][0-9.]*)" % re.escape(file_name), sources, file_name)

    qt = find(r"qt_version:[\s\S]*?default:\s*'([0-9.]+)'", workflow, "Qt")
    mgba = find(r'set\(AIPLAYSALL_MGBA_TAG\s+"([0-9.]+)"\)', read(commit, "SerialPrograms/cmake/Mgba.cmake"), "mGBA")
    esptool = find(r'\$esptoolTag\s*=\s*"v([0-9.]+)"', workflow, "esptool")
    sdl_header = read(commit, "3rdParty/SDL3/SDL_version.h")
    sdl = ".".join(
        find(r"#define SDL_%s_VERSION\s+(\d+)" % part, sdl_header, "SDL")
        for part in ("MAJOR", "MINOR", "MICRO")
    )
    json_header = read(commit, "3rdParty-Core/nlohmann/json_fwd.hpp")
    nlohmann = ".".join(
        find(r"#define NLOHMANN_JSON_VERSION_%s\s+(\d+)" % part, json_header, "nlohmann json")
        for part in ("MAJOR", "MINOR", "PATCH")
    )
    data_channel = read(commit, "SerialPrograms/cmake/DataChannel.cmake")
    libdatachannel = find(r'set\(AIPLAYSALL_DATACHANNEL_TAG\s+"v([0-9.]+)"\)', data_channel, "libdatachannel")
    mbedtls = find(r'set\(AIPLAYSALL_MBEDTLS_TAG\s+"v([0-9.]+)"\)', data_channel, "Mbed TLS")
    monocypher = folder_version(commit, "3rdParty", "Monocypher-", "Monocypher")
    miniz = folder_version(commit, "3rdParty-Core", "miniz-", "miniz")
    opencv = folder_version(commit, "3rdParty", "opencv-", "OpenCV")

    return [
        component("Qt", qt, "LGPL-3.0-only", "pkg:generic/qt@%s" % qt, group="The Qt Company",
                  description="Qt 6 (Core, Gui, Widgets, Multimedia with its FFmpeg backend, Svg, Network), deployed with windeployqt",
                  url="https://www.qt.io/"),
        component("OpenCV", opencv, "Apache-2.0", "pkg:github/opencv/opencv@%s" % opencv,
                  files=("opencv_world4120.lib", "opencv_world4120.zip"), sums=sums, url="https://opencv.org/"),
        component("ONNX Runtime", source_version("onnxruntime.dll"), "MIT",
                  "pkg:github/microsoft/onnxruntime@%s" % source_version("onnxruntime.dll"),
                  files=("onnxruntime.dll", "onnxruntime_providers_shared.dll"), sums=sums,
                  url="https://onnxruntime.ai/"),
        component("Tesseract (Pokemon Automation's build)", source_version("tesseractPA.dll"), "Apache-2.0",
                  "pkg:github/tesseract-ocr/tesseract@%s" % source_version("tesseractPA.dll"),
                  files=("tesseractPA.dll",), sums=sums, url="https://github.com/tesseract-ocr/tesseract"),
        component("SDL", sdl, "Zlib", "pkg:github/libsdl-org/SDL@release-%s" % sdl,
                  files=("SDL3.dll",), sums=sums, url="https://www.libsdl.org/"),
        component("zlib", source_version("zlib1.dll"), "Zlib", "pkg:github/madler/zlib@v%s" % source_version("zlib1.dll"),
                  files=("zlib1.dll",), sums=sums, url="https://zlib.net/"),
        component("mGBA (libmgba, Game Boy and GBA cores)", mgba, "MPL-2.0", "pkg:github/mgba-emu/mgba@%s" % mgba,
                  description="Built from the release tag; inside it blip_buf (LGPL-2.1-or-later) and inih (BSD-3-Clause)",
                  url="https://mgba.io/"),
        component("libdatachannel", libdatachannel, "MPL-2.0",
                  "pkg:github/paullouisageneau/libdatachannel@v%s" % libdatachannel,
                  description="Built from the release tag; with it libjuice (MPL-2.0), usrsctp (BSD-3-Clause) and plog (MIT)",
                  url="https://libdatachannel.org/"),
        component("Mbed TLS", mbedtls, "Apache-2.0 OR GPL-2.0-or-later", "pkg:github/Mbed-TLS/mbedtls@v%s" % mbedtls,
                  description="Built from the release tag, for libdatachannel",
                  url="https://github.com/Mbed-TLS/mbedtls"),
        component("Monocypher", monocypher, "BSD-2-Clause OR CC0-1.0",
                  "pkg:github/LoupVaillant/Monocypher@%s" % monocypher, url="https://monocypher.org/"),
        component("nlohmann json", nlohmann, "MIT", "pkg:github/nlohmann/json@v%s" % nlohmann,
                  url="https://github.com/nlohmann/json"),
        component("miniz", miniz, "MIT", "pkg:github/richgel999/miniz@%s" % miniz,
                  url="https://github.com/richgel999/miniz"),
        component("QDarkStyleSheet", None, "MIT AND CC-BY-4.0", "pkg:github/ColinDuquesnoy/QDarkStyleSheet",
                  description="Style sheet and pictures, in 3rdParty/qdarkstyle"),
        component("Qt Wav Reader", None, "BSD-3-Clause", None,
                  description="wavfile.cpp from Qt 5.15's multimedia examples, in 3rdParty/QtWavFile"),
        component("esptool", esptool, "GPL-2.0-or-later", "pkg:github/espressif/esptool@v%s" % esptool,
                  description="A separate program in Tools/esptool that the setup starts to flash ESP32 boards",
                  url="https://github.com/espressif/esptool"),
    ]


def main(argv):
    if len(argv) not in (4, 5):
        print(__doc__, file=sys.stderr)
        return 2
    build, commit, zip_sha256 = argv[1], argv[2], argv[3]
    try:
        parts = components(commit)
        packages = find(r"repository: 'PokemonAutomation/Packages'\s*\n\s*ref: '([0-9a-f]{40})'",
                        read(commit, WORKFLOW), "Pokemon Automation's Packages")
    except (subprocess.CalledProcessError, LookupError) as error:
        print("sbom.py: %s" % error, file=sys.stderr)
        return 1
    bom = {
        "bomFormat": "CycloneDX",
        "specVersion": "1.6",
        "serialNumber": "urn:uuid:%s" % uuid.uuid4(),
        "version": 1,
        "metadata": {
            "timestamp": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "tools": {"components": [{"type": "application", "name": "sbom.py (AIPlaysAll)"}]},
            "component": {
                "type": "application",
                "bom-ref": "aiplaysall@%s" % build,
                "name": "AIPlaysAll",
                "version": build,
                "licenses": [{"license": {"id": "MIT"}}],
                "purl": "pkg:github/MajorLOL/AIPlaysAll@v%s" % build,
                "hashes": [{"alg": "SHA-256", "content": zip_sha256}],
                "properties": [
                    {"name": "aiplaysall:commit", "value": commit},
                    {"name": "aiplaysall:file", "value": "AIPlaysAll-Windows.zip"},
                ],
                "externalReferences": [
                    {"type": "vcs", "url": "https://github.com/MajorLOL/AIPlaysAll/tree/%s" % commit},
                    {
                        "type": "distribution",
                        "url": "https://github.com/PokemonAutomation/Packages/tree/%s" % packages,
                        "comment": "Pokemon Automation's Packages (pictures, OCR models, firmware): downloaded at the first start, checked by SHA-256, not in the zip",
                    },
                ],
            },
        },
        "components": parts,
        "dependencies": [
            {"ref": "aiplaysall@%s" % build, "dependsOn": [p["bom-ref"] for p in parts]}
        ],
    }
    text = json.dumps(bom, indent=2, ensure_ascii=False) + "\n"
    if len(argv) == 5:
        with open(argv[4], "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
