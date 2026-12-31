// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

/**
 * @file
 * @brief C embedding API for VisionOpenXR.framework
 *
 * Attach Compositor Services and forward lifecycle and selection events from the
 * visionOS host. OpenXR clients use the standard Khronos headers.
 * Return values use numeric XrResult values (zero success, positive status, negative error)
 *
 * @par Execution and ownership
 * One compositor host per app process is supported. Attach on the main thread before
 * creating OpenXR instances. Frame execution is serial. Input/lifecycle forwarding uses
 * runtime locking and may overlap the render path. Reattachment must not overlap frames
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Embedding contract version (pass exactly this value to vxrCompositorAttach) */
#define VXR_EMBEDDING_ABI_VERSION 3

	/** @brief Host-only notification to change the native immersive-space style
	 * @param[in] environmentBlendMode Khronos value: 1 OPAQUE/full or 3 ALPHA_BLEND/mixed
	 * @param[in] context Borrowed opaque context supplied at attachment
	 * @details Called after native submission closes (GPU completion may still be pending), outside the runtime lock, on the render
	 * thread. Schedule UI work asynchronously without waiting for the main thread.
	 * Report actual immersion through vxrCompositorReportImmersion. xrEndFrame drives every request. Do not reattach from it
	 */
	typedef void ( *VxrImmersionRequestCallback )( uint32_t environmentBlendMode, void *context );

	/** @brief Native host configuration copied during attachment */
	typedef struct VxrCompositorConfiguration
	{
		uint32_t structSize;						  ///< Must equal sizeof(VxrCompositorConfiguration)
		uint32_t initialEnvironmentBlendMode;		  ///< Actual initial native style: 1 full, 3 mixed
		VxrImmersionRequestCallback requestImmersion; ///< Optional callback (nonnull enables both OpenXR blend modes)
		void *context;								  ///< Borrowed context (keep alive until detachment or replacement and completion of queued UI work)
	} VxrCompositorConfiguration;

	/** @brief Report observed native immersion from the platform shell
	 * @param[in] environmentBlendMode 1 for amount 1/full, 3 for amount 0/mixed, 0 for intermediate/unknown
	 * @return XR_SUCCESS, validation failure for other values, or call-order error without a host
	 * @details Thread-safe relative to frame execution. Report from the native immersion
	 * observer, not immediately after changing a SwiftUI binding. Calls must not race
	 * attachment/replacement and stale callbacks from replaced hosts must be removed
	 */
	__attribute__( ( visibility( "default" ) ) ) int32_t vxrCompositorReportImmersion( uint32_t environmentBlendMode );

	/** @brief Attach and retain the app's compositor renderer and initialize the native host
	 *
	 * @param[in] abiVersion Header ABI version (checked before using layerRenderer)
	 * @param[in] layerRenderer Borrowed cp_layer_renderer_t bridged to void* (retained by the SDK)
	 * @param[in] configuration Borrowed configuration copied during this call (null selects full-only hosting)
	 *
	 * @return XR_SUCCESS, XR_ERROR_VALIDATION_FAILURE for version/null errors,
	 * XR_ERROR_CALL_ORDER_INVALID for an open previous frame, or XR_ERROR_RUNTIME_FAILURE
	 *
	 * @pre Main thread, before OpenXR instance creation. Configure BGRA8Unorm_sRGB,
	 * Depth32Float, the declared initial immersion style and no foveation. Reattach only after the old render loop stops
	 * @details The engine's xrWaitFrame/xrEndFrame drive native frames. This call is not a
	 * general multihost API and does not grant input focus. With requestImmersion installed,
	 * enumerate OPAQUE and ALPHA_BLEND. Without it only OPAQUE is supported. Mixed hosting
	 * requires the callback. Reattachment with live instances must preserve device and
	 * blend capabilities. The native host permits one live compositor session.
	 * ALPHA_BLEND projection currently requires optional OpenXR depth as a documented
	 * compatibility limitation. Empty alpha frames remain valid without depth. The host remains retained until
	 * vxrCompositorDetach, replacement or process teardown
	 */
	__attribute__( ( visibility( "default" ) ) ) int32_t vxrCompositorAttach( uint32_t abiVersion, void *layerRenderer, const VxrCompositorConfiguration *configuration );

	/** @brief Release the attached compositor host and stop its ARKit sessions
	 * @return XR_SUCCESS, including when nothing is attached, or XR_ERROR_CALL_ORDER_INVALID while a native frame is open
	 * @pre Main thread, after the render loop stops and the OpenXR client has handled EXITING and released its resources
	 * @details Stops world tracking and floor detection so they don't outlive the app's immersive space. A later attach
	 * creates a new host
	 */
	__attribute__( ( visibility( "default" ) ) ) int32_t vxrCompositorDetach( void );

	/** @brief A rectangular overlay target for system hover, independent of the app renderer
	 * @details Coordinates use OpenXR LOCAL, metres, +Y up and -Z forward.
	 * The local rectangle lies in XY and faces +Z, matching a front-facing UI panel
	 */
	typedef struct VxrHoverRegion
	{
		uint64_t identifier;	///< Stable nonzero app identifier, unique within a frame
		float orientation[ 4 ]; ///< Normalized quaternion in x, y, z, w order
		float position[ 3 ];	///< Rectangle centre in OpenXR LOCAL coordinates
		float size[ 2 ];		///< Positive width and height in metres
	} VxrHoverRegion;

	/** @brief Query whether the attached compositor supports overlay hover
	 * @return One when R8Uint tracking areas were configured, zero otherwise
	 * @pre Call on the serial render path after attachment, never during replacement
	 * @details This optional SDK capability isn't an OpenXR extension and exposes no gaze data
	 */
	__attribute__( ( visibility( "default" ) ) ) uint32_t vxrCompositorSupportsHover( void );

	/** @brief Copy overlay hover targets for the current frame
	 * @param[in] count Number of regions, at most 64, zero clears the current targets
	 * @param[in] regions Borrowed array copied during the call, nullable only when count is zero
	 * @return XR_SUCCESS, validation/pose error, unsupported-feature error, or call-order error
	 * @pre Call serially between xrBeginFrame and xrEndFrame on the render thread
	 * @details Regions are consumed at presentation and must be supplied again each frame.
	 * Later regions cover earlier ones without scene-depth occlusion. Use only for overlay UI.
	 * Invalid input clears the current targets. Inactive or untracked frames don't show hover.
	 * The system applies effects privately. Input still uses standard OpenXR actions
	 */
	__attribute__( ( visibility( "default" ) ) ) int32_t vxrCompositorSetHoverRegions( uint32_t count, const VxrHoverRegion *regions );

	/** @brief Forward compositor availability to all live sessions
	 *
	 * @param[in] active Nonzero while the compositor can render, zero on pause or invalidation
	 *
	 * @return XR_SUCCESS or the first negative result from session lifecycle transport
	 * @details Does not register input availability. Deactivation clears session input and
	 * initiates stopping. The render path must still complete outstanding GPU work
	 */
	__attribute__( ( visibility( "default" ) ) ) int32_t vxrCompositorSetActive( uint32_t active );

	/** @brief Report whether the shell is able to deliver native spatial-selection events
	 *
	 * @param[in] enabled Nonzero while the scene is active and the event callback is installed
	 *
	 * @return XR_SUCCESS or the first negative result from session input transport
	 * @details Persisted for newly created sessions. FOCUSED additionally requires a running,
	 * active compositor session. Disable on scene inactivity/teardown to avoid stale input
	 */
	__attribute__( ( visibility( "default" ) ) ) int32_t vxrCompositorSetInputEnabled( uint32_t enabled );

	/** @brief Forward an event-scoped native pinch ray into the OpenXR action transport
	 *
	 * @param[in] hand Logical slot: 0 left, 1 right (keep the same slot throughout an event)
	 * @param[in] phase 0 active, 1 ended, 2 cancelled (end and cancel both release selection)
	 * @param[in] origin Borrowed array of three finite LOCAL/world coordinates in metres
	 * @param[in] direction Borrowed array of three finite ray components (normalized internally)
	 *
	 * @return XR_SUCCESS or a validation/pose/session transport error. Nonfocused native
	 * transport produces no action input. XR_SESSION_NOT_FOCUSED is not propagated here
	 *
	 * @pre Both arrays must contain three floats during an active phase. On release they may
	 * be null. Values are copied during this call. Axes are right-handed +Y up, -Z forward
	 * @details The runtime rotates OpenXR -Z onto the ray and timestamps the event. This is
	 * gesture-scoped selection, not continuous gaze tracking, grip tracking or a hand skeleton
	 */
	__attribute__( ( visibility( "default" ) ) ) int32_t vxrCompositorSubmitSelection( uint32_t hand, uint32_t phase, const float *origin, const float *direction );

#ifdef __cplusplus
}
#endif
