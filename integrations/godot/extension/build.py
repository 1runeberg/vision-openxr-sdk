#!/usr/bin/env python3
# Copyright 2026-27 Rune Berg
# SPDX-License-Identifier: Apache-2.0
"""Build the vision-openxr GDExtension: a static xcframework for visionOS and a macOS editor stub"""

import argparse
import shutil
import subprocess
from pathlib import Path


def main():
    here = Path(__file__).resolve().parent
    root = here.parents[2]

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--godot-editor",
        type=Path,
        help="Editor binary matching the engine, used to dump the extension API",
    )
    parser.add_argument(
        "--sdk",
        type=Path,
        default=root / "sdk/metal/xros",
        help="SDK directory containing VisionOpenXR.framework",
    )
    parser.add_argument(
        "--openxr-include", type=Path, help="Include directory containing openxr/openxr.h"
    )
    parser.add_argument("--scons", default="scons")
    parser.add_argument("--jobs", default="8")
    args = parser.parse_args()

    build = here / "build"
    api = build / "api"
    sdk = args.sdk.resolve()
    openxr = args.openxr_include
    if openxr is None and args.godot_editor:
        openxr = args.godot_editor.resolve().parents[1] / "thirdparty/openxr/include"

    if openxr is None or not (openxr / "openxr/openxr.h").is_file():
        parser.error("Pass --openxr-include or use an editor from the Godot checkout's bin directory")

    api.mkdir(parents=True, exist_ok=True)

    # Bindings have to match the engine the app is exported with, not a godot-cpp release
    if args.godot_editor:
        subprocess.run(
            [
                args.godot_editor.resolve(),
                "--headless",
                "--dump-extension-api",
                "--dump-gdextension-interface-json",
            ],
            cwd=api,
            check=True,
        )

    if not all(
        (api / name).is_file()
        for name in ("extension_api.json", "gdextension_interface.json")
    ):
        parser.error("Missing extension API in build/api, pass --godot-editor")

    if not (sdk / "VisionOpenXR.framework/VisionOpenXR").is_file():
        parser.error("--sdk must contain VisionOpenXR.framework")

    subprocess.run(
        [
            args.scons,
            f"-j{args.jobs}",
            "custom_tools=tools",
            "platform=visionos",
            "arch=arm64",
            "target=template_debug",
            f"custom_api_file={api / 'extension_api.json'}",
            f"gdextension_dir={api}",
            f"vision_openxr_sdk={sdk}",
            f"openxr_include={openxr.resolve()}",
        ],
        cwd=here,
        check=True,
    )

    xros = subprocess.check_output(
        ["xcrun", "--sdk", "xros", "--show-sdk-path"], text=True
    ).strip()
    support = sdk / "Support"
    subprocess.run(
        [
            "xcrun",
            "swiftc",
            "-parse-as-library",
            "-emit-library",
            "-static",
            "-O",
            "-module-name",
            "VisionOpenXRGodotHost",
            "-target",
            "arm64-apple-xros26.0",
            "-sdk",
            xros,
            "-F",
            sdk,
            "-module-cache-path",
            build / "module_cache",
            "-file-prefix-map",
            f"{root}=.",
            here / "src/vision_openxr_host.swift",
            support / "immersion_host.swift",
            support / "selection_input.swift",
            "-o",
            build / "libvision-openxr-host.a",
        ],
        cwd=build,
        check=True,
    )

    # One archive with the extension, its Swift host and godot-cpp
    merged = build / "libvision-openxr.a"
    godot_cpp = (
        root / "third_party/godot-cpp/bin/libgodot-cpp.visionos.template_debug.arm64.a"
    )
    subprocess.run(
        [
            "xcrun",
            "libtool",
            "-static",
            "-no_warning_for_no_symbols",
            "-o",
            merged,
            build / "libvision-openxr-cpp.visionos.template_debug.arm64.a",
            build / "libvision-openxr-host.a",
            godot_cpp,
        ],
        check=True,
    )

    # macOS editor stub, universal so it loads on both editor architectures
    subprocess.run(
        [
            "xcrun",
            "--sdk",
            "macosx",
            "clang",
            "-dynamiclib",
            "-O2",
            "-arch",
            "arm64",
            "-arch",
            "x86_64",
            "-mmacosx-version-min=11.0",
            "-install_name",
            "@rpath/vision-openxr-editor.macos.dylib",
            "-I",
            root / "third_party/godot-cpp/gen/include",
            here / "editor/editor_stub.c",
            "-o",
            build / "vision-openxr-editor.macos.dylib",
        ],
        check=True,
    )

    output = build / "vision-openxr.xcframework"
    shutil.rmtree(output, ignore_errors=True)
    subprocess.run(
        ["xcodebuild", "-create-xcframework", "-library", merged, "-output", output],
        check=True,
        stdout=subprocess.DEVNULL,
    )
    print(output)


if __name__ == "__main__":
    main()
