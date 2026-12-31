// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <godot_cpp/classes/open_xr_extension_wrapper.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <openxr/openxr.h>

#include <atomic>
#include <mutex>

class VisionOpenXRBridge : public godot::OpenXRExtensionWrapper {
	GDCLASS(VisionOpenXRBridge, godot::OpenXRExtensionWrapper);

	std::mutex mutex;

	// Main-thread snapshot consumed once by the render thread
	godot::Array regions;

	XrSpace local_space = XR_NULL_HANDLE;
	std::atomic<bool> focused = false;

	PFN_xrCreateReferenceSpace create_reference_space = nullptr;
	PFN_xrLocateSpace locate_space = nullptr;
	PFN_xrDestroySpace destroy_space = nullptr;

protected:
	static void _bind_methods();

public:

	/** @brief Copy dictionaries containing id, transform and size in play-space metres */
	void set_hover_regions(const godot::Array &p_regions);

	godot::Dictionary _get_requested_extensions(uint64_t p_xr_version) override;

	void _on_instance_created(uint64_t p_instance) override;

	void _on_state_focused() override;
	void _on_state_visible() override;
	void _on_state_stopping() override;

	/** @brief Convert and submit between xrBeginFrame and xrEndFrame on the render thread */
	void _on_pre_render() override;

	void _on_session_destroyed() override;
};
