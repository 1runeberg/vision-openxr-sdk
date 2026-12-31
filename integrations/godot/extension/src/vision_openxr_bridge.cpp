// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

#include "vision_openxr_bridge.h"

#include <godot_cpp/classes/open_xrapi_extension.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <vision_openxr.h>

#include <vector>

using namespace godot;

void VisionOpenXRBridge::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_hover_regions", "regions"), &VisionOpenXRBridge::set_hover_regions);
}

void VisionOpenXRBridge::set_hover_regions(const Array &p_regions) {
	std::lock_guard<std::mutex> lock(mutex);
	regions.clear();
	ERR_FAIL_COND(p_regions.size() > 64);

	for (int64_t i = 0; i < p_regions.size(); i++) {
		ERR_FAIL_COND(p_regions[i].get_type() != Variant::DICTIONARY);

		const Dictionary region = p_regions[i];
		ERR_FAIL_COND(!region.has("id") || !region.has("transform") || !region.has("size"));
		ERR_FAIL_COND(region["id"].get_type() != Variant::INT);
		ERR_FAIL_COND(region["transform"].get_type() != Variant::TRANSFORM3D);
		ERR_FAIL_COND(region["size"].get_type() != Variant::VECTOR2);
	}

	regions = p_regions.duplicate(true);
}

Dictionary VisionOpenXRBridge::_get_requested_extensions(uint64_t p_xr_version) {
	return Dictionary();
}

void VisionOpenXRBridge::_on_instance_created(uint64_t p_instance) {
	Ref<OpenXRAPIExtension> api = get_openxr_api();
	create_reference_space = reinterpret_cast<PFN_xrCreateReferenceSpace>(api->get_instance_proc_addr("xrCreateReferenceSpace"));
	locate_space = reinterpret_cast<PFN_xrLocateSpace>(api->get_instance_proc_addr("xrLocateSpace"));
	destroy_space = reinterpret_cast<PFN_xrDestroySpace>(api->get_instance_proc_addr("xrDestroySpace"));
}

void VisionOpenXRBridge::_on_state_focused() {
	focused = true;
}

void VisionOpenXRBridge::_on_state_visible() {
	focused = false;
}

void VisionOpenXRBridge::_on_state_stopping() {
	focused = false;
}

void VisionOpenXRBridge::_on_pre_render() {
	Array snapshot;
	{
		std::lock_guard<std::mutex> lock(mutex);
		snapshot = regions;
		regions = Array();
	}

	if (!vxrCompositorSupportsHover() || !create_reference_space || !locate_space || !destroy_space) {
		return;
	}

	Ref<OpenXRAPIExtension> api = get_openxr_api();
	if (snapshot.is_empty() || !focused) {
		vxrCompositorSetHoverRegions(0, nullptr);
		return;
	}

	if (local_space == XR_NULL_HANDLE) {
		XrReferenceSpaceCreateInfo info = { XR_TYPE_REFERENCE_SPACE_CREATE_INFO };
		info.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
		info.poseInReferenceSpace.orientation.w = 1.0f;

		if (XR_FAILED(create_reference_space(reinterpret_cast<XrSession>(api->get_session()), &info, &local_space))) {
			vxrCompositorSetHoverRegions(0, nullptr);
			return;
		}
	}

	XrSpaceLocation location = { XR_TYPE_SPACE_LOCATION };
	const XrSpaceLocationFlags valid = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
	const XrSpace play_space = reinterpret_cast<XrSpace>(api->get_play_space());
	if (XR_FAILED(locate_space(play_space, local_space, XrTime(api->get_predicted_display_time()), &location)) || (location.locationFlags & valid) != valid) {
		vxrCompositorSetHoverRegions(0, nullptr);
		return;
	}

	const XrQuaternionf &q = location.pose.orientation;
	const XrVector3f &p = location.pose.position;
	Transform3D local_from_play(Basis(Quaternion(q.x, q.y, q.z, q.w)), Vector3(p.x, p.y, p.z));

	std::vector<VxrHoverRegion> native_regions;
	native_regions.reserve(snapshot.size());

	for (int64_t i = 0; i < snapshot.size(); i++) {
		const Dictionary region = snapshot[i];
		Transform3D transform = local_from_play * Transform3D(region["transform"]);
		Vector2 size = region["size"];
		Quaternion rotation = transform.basis.get_rotation_quaternion();
		native_regions.push_back({ uint64_t(int64_t(region["id"])),
				{ float(rotation.x), float(rotation.y), float(rotation.z), float(rotation.w) },
				{ float(transform.origin.x), float(transform.origin.y), float(transform.origin.z) },
				{ float(size.x), float(size.y) } });
	}

	const int32_t result = vxrCompositorSetHoverRegions(uint32_t(native_regions.size()), native_regions.data());
	ERR_FAIL_COND_MSG(result < 0, "VisionOpenXR rejected overlay hover regions");
}

void VisionOpenXRBridge::_on_session_destroyed() {
	focused = false;

	if (local_space != XR_NULL_HANDLE && destroy_space) {
		destroy_space(local_space);
	}

	local_space = XR_NULL_HANDLE;

	std::lock_guard<std::mutex> lock(mutex);
	regions.clear();
}
