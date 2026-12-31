# Copyright 2026-27 Rune Berg
# SPDX-License-Identifier: Apache-2.0

import subprocess
import sys
from pathlib import Path

import common_compiler_flags


# visionOS device builds for godot-cpp, adapted from its iOS tool
def options(opts):
    opts.Add("visionos_min_version", "Target minimum visionOS version", "26.0")
    opts.Add("VISIONOS_SDK_PATH", "Path to the visionOS SDK", "")
    opts.Add("vision_openxr_sdk", "SDK directory containing VisionOpenXR.framework", "")


def exists(env):
    return sys.platform == "darwin"


def generate(env):
    if env["arch"] != "arm64":
        raise ValueError("Only arm64 is supported on visionOS")

    if env["VISIONOS_SDK_PATH"] == "":
        env["VISIONOS_SDK_PATH"] = subprocess.check_output(
            ["xcrun", "--sdk", "xros", "--show-sdk-path"], text=True
        ).strip()

    for variable, tool in (
        ("CC", "clang"),
        ("CXX", "clang++"),
        ("AR", "ar"),
        ("RANLIB", "ranlib"),
    ):
        env[variable] = subprocess.check_output(
            ["xcrun", "--sdk", "xros", "--find", tool], text=True
        ).strip()

    env["SHLIBSUFFIX"] = ".dylib"

    target = ["-target", "arm64-apple-xros" + env["visionos_min_version"]]
    env.Append(CCFLAGS=target + ["-isysroot", env["VISIONOS_SDK_PATH"]])

    source_root = Path(__file__).resolve().parents[4]
    env.Append(CCFLAGS=[f"-ffile-prefix-map={source_root}=."])

    env.Append(
        LINKFLAGS=target
        + ["-isysroot", env["VISIONOS_SDK_PATH"], "-F" + env["VISIONOS_SDK_PATH"]]
    )
    env.Append(
        CPPDEFINES=["VISIONOS_ENABLED", "APPLE_EMBEDDED_ENABLED", "UNIX_ENABLED"]
    )

    if env["lto"] == "auto":
        env["lto"] = "none"

    common_compiler_flags.generate(env)
