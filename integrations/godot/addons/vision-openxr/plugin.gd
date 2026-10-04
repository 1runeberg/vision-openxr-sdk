# Copyright 2026 Rune Berg
# SPDX-License-Identifier: Apache-2.0

@tool
extends EditorPlugin

class RuntimeExport extends EditorExportPlugin:
	func _get_name() -> String:
		return "VisionOpenXR"

	func _supports_platform(platform: EditorExportPlatform) -> bool:
		return platform.get_os_name() == "visionOS"

	func _export_begin(features: PackedStringArray, _debug: bool, _path: String, _flags: int) -> void:
		if not features.has("visionos"):
			return

		add_apple_embedded_platform_embedded_framework("res://addons/vision-openxr/bin/VisionOpenXR.framework")

		var linker_flags := "-ObjC -Wl,-u,_main -lc++ -lz -liconv"
		for framework in [
			"UIKit",
			"Foundation",
			"Metal",
			"MetalKit",
			"MetalFX",
			"QuartzCore",
			"CompositorServices",
			"ARKit",
			"GameController",
			"CoreMotion",
			"CoreAudio",
			"AudioToolbox",
			"AVFoundation",
			"CoreMedia",
			"CoreVideo",
			"Security",
			"SystemConfiguration",
			"UniformTypeIdentifiers",
			"CoreText",
			"CoreGraphics",
			"GameKit",
			"Photos",
		]:
			linker_flags += " -framework " + framework

		add_apple_embedded_platform_linker_flags(linker_flags)
		add_apple_embedded_platform_plist_content(
			"<key>NSWorldSensingUsageDescription</key>"
			+ "<string>Keep the OpenXR scene anchored in your space</string>"
			+ "<key>NSLocalNetworkUsageDescription</key>"
			+ "<string>Connect to the Godot editor for remote debugging</string>"
		)

var exporter: RuntimeExport

func _enter_tree() -> void:
	exporter = RuntimeExport.new()
	add_export_plugin(exporter)

func _exit_tree() -> void:
	remove_export_plugin(exporter)
