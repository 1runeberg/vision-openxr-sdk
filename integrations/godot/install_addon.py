#!/usr/bin/env python3
# Copyright 2026-27 Rune Berg
# SPDX-License-Identifier: Apache-2.0

"""Install the vision-openxr Godot addon, runtime framework and GDExtension into a project"""

import argparse
import shutil
import tempfile
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
files = ("plugin.cfg", "plugin.gd", "vision_openxr.gdextension")


def install(project: Path, framework: Path, extension_build: Path = here / "lib"):
    source = here / "addons/vision-openxr"
    xcframework = extension_build / "vision-openxr.xcframework"
    editor_stub = extension_build / "vision-openxr-editor.macos.dylib"

    if not (project / "project.godot").is_file():
        raise SystemExit(f"Missing Godot project: {project}")

    if not (framework / "VisionOpenXR").is_file():
        raise SystemExit(f"Missing runtime framework: {framework}")

    if not xcframework.is_dir() or not editor_stub.is_file():
        raise SystemExit(
            f"Missing GDExtension in {extension_build}, check the package or select a rebuild with --extension-build"
        )

    addon = project / "addons/vision-openxr"
    addon.parent.mkdir(parents=True, exist_ok=True)

    # Finish copying before replacing the installed addon
    with tempfile.TemporaryDirectory(
        prefix=".vision-openxr-", dir=addon.parent
    ) as staging:
        staged = Path(staging) / "vision-openxr"
        binaries = staged / "bin"
        binaries.mkdir(parents=True)
        for name in files:
            shutil.copy2(source / name, staged / name)

        shutil.copy2(root / "LICENSE", staged / "LICENSE")
        shutil.copy2(here / "lib/godot_cpp_license.txt", staged / "godot_cpp_license.txt")

        for built in (framework, xcframework):
            shutil.copytree(built, binaries / built.name)

        shutil.copy2(editor_stub, binaries / editor_stub.name)
        backup = Path(staging) / "previous"
        if addon.exists():
            addon.rename(backup)

        try:
            staged.rename(addon)
        except OSError:
            if backup.exists():
                backup.rename(addon)

            raise

    return addon


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument(
        "--framework", type=Path, default=root / "sdk/metal/xros/VisionOpenXR.framework"
    )
    parser.add_argument(
        "--extension-build", type=Path, default=here / "lib"
    )
    args = parser.parse_args()

    if not (args.project / "project.godot").is_file():
        parser.error("--project must contain project.godot")

    print(
        "Installed:",
        install(
            args.project.resolve(),
            args.framework.resolve(),
            args.extension_build.resolve(),
        ),
    )
