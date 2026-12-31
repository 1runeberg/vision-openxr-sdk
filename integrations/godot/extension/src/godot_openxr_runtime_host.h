// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

// Mirrors platform/visionos/openxr_runtime_host.h in the Godot engine, keep them in sync

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GodotOpenXRRuntimeHost {
	uint32_t struct_size;
	void *context;
	void (*configure_layer)(void *context, const void *capabilities, void *configuration);
	bool (*attach)(void *context, void *layer_renderer, double immersion);
	void (*set_rendering)(void *context, bool rendering);
	void (*set_scene_active)(void *context, bool active);
	void (*report_immersion)(void *context, double amount);
	void (*detach)(void *context);
} GodotOpenXRRuntimeHost;

void godot_visionos_set_openxr_runtime_host(const GodotOpenXRRuntimeHost *p_host);
void godot_visionos_request_openxr_immersion(int32_t p_full);

#ifdef __cplusplus
}
#endif
