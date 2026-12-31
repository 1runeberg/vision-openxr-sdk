// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

#include "godot_openxr_runtime_host.h"
#include "vision_openxr_bridge.h"
#include "vision_openxr_host.h"

#include <gdextension_interface.h>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

// Register before Godot opens the immersive space
// Keep this beside the entry symbol so the linker retains it
struct HostRegistration {
	HostRegistration() {
		vxr_godot_set_request_immersion(godot_visionos_request_openxr_immersion);

		GodotOpenXRRuntimeHost host = {};
		host.struct_size = sizeof(host);
		host.configure_layer = vxr_godot_configure_layer;
		host.attach = vxr_godot_attach;
		host.set_rendering = vxr_godot_set_rendering;
		host.set_scene_active = vxr_godot_set_scene_active;
		host.report_immersion = vxr_godot_report_immersion;
		host.detach = vxr_godot_detach;
		godot_visionos_set_openxr_runtime_host(&host);
	}
};

static HostRegistration host_registration;
static VisionOpenXRBridge *bridge = nullptr;

static void initialize_vision_openxr(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}

	GDREGISTER_CLASS(VisionOpenXRBridge);

	bridge = memnew(VisionOpenXRBridge);
	bridge->register_extension_wrapper();
	Engine::get_singleton()->register_singleton("VisionOpenXRBridge", bridge);
}

static void uninitialize_vision_openxr(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE || !bridge) {
		return;
	}

	Engine::get_singleton()->unregister_singleton("VisionOpenXRBridge");
	memdelete(bridge);
	bridge = nullptr;
}

extern "C" {

GDExtensionBool GDE_EXPORT vision_openxr_godot_init(GDExtensionInterfaceGetProcAddress p_get_proc_address, GDExtensionClassLibraryPtr p_library, GDExtensionInitialization *r_initialization) {
	GDExtensionBinding::InitObject init(p_get_proc_address, p_library, r_initialization);
	init.register_initializer(initialize_vision_openxr);
	init.register_terminator(uninitialize_vision_openxr);
	init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_CORE);

	return init.init();
}
}
