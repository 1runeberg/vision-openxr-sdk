// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

// The runtime is visionOS-only, so the macOS editor stub registers nothing

#include <gdextension_interface.h>

static void initialize(void *p_userdata, GDExtensionInitializationLevel p_level) {
}

static void deinitialize(void *p_userdata, GDExtensionInitializationLevel p_level) {
}

GDExtensionBool vision_openxr_godot_init(GDExtensionInterfaceGetProcAddress p_get_proc_address, GDExtensionClassLibraryPtr p_library, GDExtensionInitialization *r_initialization) {
	r_initialization->minimum_initialization_level = GDEXTENSION_INITIALIZATION_CORE;
	r_initialization->userdata = 0;
	r_initialization->initialize = initialize;
	r_initialization->deinitialize = deinitialize;
	return 1;
}
