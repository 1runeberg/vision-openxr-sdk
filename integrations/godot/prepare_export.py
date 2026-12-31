#!/usr/bin/env python3
# Copyright 2026-27 Rune Berg
# SPDX-License-Identifier: Apache-2.0

"""Prepare a Godot visionOS export using the public Metal SDK"""

import argparse
import json
import plistlib
import re
import shutil
import zipfile
from pathlib import Path

import install_addon


def update_preset(previous: str, template: Path, team: str) -> str:
    sections = re.split(r"(?m)(?=^\[[^\]\r\n]+\]$)", previous)
    indices = set()
    matches = []

    for section in sections:
        header = re.match(r"\[preset\.(\d+)(\.options)?\]", section)
        if not header:
            continue

        index = int(header[1])
        indices.add(index)
        if not header[2] and re.search(
            r'^name\s*=\s*"Vision Pro OpenXR"\s*$', section, re.MULTILINE
        ):
            matches.append(index)

    if len(matches) > 1:
        raise ValueError(
            "Multiple Vision Pro OpenXR presets, keep one before preparing the export"
        )

    index = matches[0] if matches else max(indices, default=-1) + 1
    remaining = []

    for section in sections:
        header = re.match(r"\[preset\.(\d+)(\.options)?\]", section)
        if not header or int(header[1]) != index:
            remaining.append(section)

    quote = json.dumps
    preset = f"""[preset.{index}]
name="Vision Pro OpenXR"
platform="visionOS"
runnable=true
advanced_options=true
dedicated_server=false
custom_features=""
export_filter="all_resources"
include_filter=""
exclude_filter="addons/vision-openxr/bin/*"
export_path=""
script_export_mode=2

[preset.{index}.options]
custom_template/debug={quote(str(template))}
custom_template/release=""
architectures/arm64=true
application/app_store_team_id={quote(team)}
application/bundle_identifier="io.runeberg.vision-openxr.godot"
application/short_version="0.1"
application/version="2"
application/export_method_debug=1
application/export_project_only=true
application/min_visionos_version="26.0"
application/app_role=1
application/immersion_style=0
modules/camera=false
"""
    prefix = "".join(remaining).rstrip()
    return (prefix + "\n\n" if prefix else "") + preset


def main():
    root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--team", required=True, help="Apple development signing team")
    parser.add_argument("--godot", type=Path, required=True)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument(
        "--extension-build",
        type=Path,
        default=root / "integrations/godot/lib",
    )
    args = parser.parse_args()

    project = args.project.resolve()
    if not (project / "project.godot").is_file():
        parser.error("--project must contain project.godot")

    archive = args.godot / "bin/libgodot.visionos.template_debug.arm64.a"
    framework = root / "sdk/metal/xros/VisionOpenXR.framework"
    if not archive.is_file() or not (framework / "VisionOpenXR").is_file():
        parser.error("Build the Godot template and check the SDK package first")

    base = args.godot / "misc/dist/apple_embedded_xcode"
    if not (base / "godot_apple_embedded.xcodeproj/project.pbxproj").is_file():
        parser.error("--godot must contain the Apple export template sources")

    out = root / "build/godot-export"
    out.mkdir(parents=True, exist_ok=True)
    template = out / "visionos-openxr-debug.zip"
    preset = project / "export_presets.cfg"
    previous = preset.read_text() if preset.exists() else ""
    try:
        updated = update_preset(previous, template, args.team)
    except ValueError as error:
        parser.error(str(error))

    lib = "libgodot.visionos.debug.xcframework"
    info = {
        "AvailableLibraries": [
            {
                "LibraryIdentifier": "xros-arm64",
                "LibraryPath": "libgodot.a",
                "SupportedArchitectures": ["arm64"],
                "SupportedPlatform": "xros",
            }
        ],
        "CFBundlePackageType": "XFWK",
        "XCFrameworkFormatVersion": "1.0",
    }

    with zipfile.ZipFile(
        template, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=1
    ) as z:
        for p in sorted(base.rglob("*")):
            rel = p.relative_to(base)
            if not p.is_file() or rel.parts[0].startswith("libgodot"):
                continue

            if p.name == "project.pbxproj":

                # The SwiftUI @main entry is already in the engine archive
                data = p.read_text().replace(
                    "SWIFT_VERSION = 5.0;",
                    'SWIFT_VERSION = 5.0;\n                OTHER_SWIFT_FLAGS = "-parse-as-library";',
                )
                z.writestr(str(rel), data)
            else:
                z.write(p, str(rel))

        z.writestr(lib + "/Info.plist", plistlib.dumps(info))
        z.write(archive, lib + "/xros-arm64/libgodot.a")

    install_addon.install(project, framework, args.extension_build.resolve())

    if preset.exists():
        shutil.copy2(preset, preset.with_suffix(".cfg.bak"))

    preset.write_text(updated)
    print("Prepared:", template)
    print("Configured runnable visionOS preset:", preset)
    print("Enable the Vision OpenXR plugin, then use Remote Deploy")


if __name__ == "__main__":
    main()
