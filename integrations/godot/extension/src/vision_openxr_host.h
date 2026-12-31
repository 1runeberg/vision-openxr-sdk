// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

// Swift host in vision_openxr_host.swift, called through the engine hook on the main thread
// except set_rendering, which the render loop calls

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void vxr_godot_set_request_immersion(void (*request_immersion)(int32_t full));
void vxr_godot_configure_layer(void *context, const void *capabilities, void *configuration);
bool vxr_godot_attach(void *context, void *layer_renderer, double immersion);
void vxr_godot_set_rendering(void *context, bool rendering);
void vxr_godot_set_scene_active(void *context, bool active);
void vxr_godot_report_immersion(void *context, double amount);
void vxr_godot_detach(void *context);

#ifdef __cplusplus
}
#endif
