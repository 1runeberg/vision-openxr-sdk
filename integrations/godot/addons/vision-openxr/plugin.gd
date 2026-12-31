# Copyright 2026-27 Rune Berg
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
		var plist := (
			"<key>NSWorldSensingUsageDescription</key>"
			+ "<string>Keep the OpenXR scene anchored in your space</string>"
			+ "<key>NSLocalNetworkUsageDescription</key>"
			+ "<string>Connect to the Godot editor for remote debugging</string>"
		)

		# Both OpenXR hand extensions need the hands usage key. Godot adds it when native hand tracking is enabled
		var hands: bool = (
			ProjectSettings.get_setting("xr/openxr/extensions/hand_tracking", false)
			or ProjectSettings.get_setting("xr/openxr/extensions/hand_interaction_profile", false)
		)
		if (
			hands
			and not ProjectSettings.get_setting("xr/visionos/enable_hand_tracking", false)
		):
			plist += (
				"<key>NSHandsTrackingUsageDescription</key>"
				+ "<string>Track your hands for OpenXR hand tracking</string>"
			)

		add_apple_embedded_platform_plist_content(plist)

var exporter: RuntimeExport

func _enter_tree() -> void:
	exporter = RuntimeExport.new()
	add_export_plugin(exporter)

func _exit_tree() -> void:
	remove_export_plugin(exporter)
