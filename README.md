# vision-openxr-sdk

An experimental [OpenXR](https://www.khronos.org/openxr/) adapter and runtime SDK for
Apple Vision Pro. Embed the runtime in your app to use OpenXR with ARKit and Compositor
Services. Your renderer draws into OpenXR swapchain images using Metal directly or
Vulkan through MoltenVK.

The optional [Godot fork](https://github.com/1runeberg/godot/tree/pub/final) shows how an
existing engine integrates its Metal renderer. The xrlib demos and
[Rift Repair](https://riftrepair.beyondreality.games/) use xrvk's Vulkan renderer from
native C++ without a game engine.

`XR_EXT_hand_tracking` exposes hand joints and `XR_EXT_hand_interaction` uses them for
pinch, poke, grasp and hand-ray aim. For gaze-based selection, the simple controller
profile exposes the system's selection ray while a pinch is active. visionOS can also
highlight overlay controls while keeping continuous gaze data private.

It currently implements a small subset of OpenXR on top of Compositor Services and ARKit
and is a proof of concept, not a complete or conformant OpenXR runtime:

- Metal, and Vulkan through [MoltenVK](https://github.com/KhronosGroup/MoltenVK)
- OpenXR sessions, spaces, swapchains and select/aim input from pinches
- Mixed and full immersion through OpenXR environment blend modes
- Optional system hover for panel UI, without exposing gaze data
- Samples using an established engine (Godot) and a native C++ library (xrlib)
- `XR_EXT_hand_tracking` exposes hand joints from ARKit
- `XR_EXT_hand_interaction` derives pinch, poke, grasp and hand-ray aim from those joints
- `XR_META_recommended_layer_resolution` reports the recommended layer size for each frame
- `XR_EXT_performance_settings` accepts frame pacing hints and reports late frames and thermal events
- `XR_EXT_spatial_entity` exposes planes and the room mesh from ARKit plane detection and scene reconstruction

Each integration needs a visionOS build, a supported graphics backend and a native immersive-space host.
The SDK supplies host adapters and a reference addon for Godot. See [Getting started](#getting-started) for setup.

## Samples

```mermaid
flowchart LR
    subgraph godot["Godot, an established engine"]
        gscene["Godot scene"] --> gxr["Godot OpenXR module"]
        addon["vision-openxr addon"]
    end
    subgraph native["xrlib, native C++"]
        demo["xrlib demo"] --> lib["xrlib for OpenXR<br/>xrvk for Vulkan"]
        helpers["vision-openxr Swift host adapter"]
    end
    gxr -->|"Metal"| rt["VisionOpenXR.framework"]
    addon --> rt
    lib -->|"Vulkan via MoltenVK"| rt
    helpers --> rt
```

- **Godot (Metal)** uses the engine's existing OpenXR backend and Metal renderer.
  The addon connects the runtime to Godot's compositor layer through a host hook in the fork. See
  [Godot integration](integrations/godot/README.md)
- **Native C++ (Vulkan)**. The [xrlib demos](https://github.com/1runeberg/xrlib-demos) and
  Rift Repair use [xrlib](https://github.com/1runeberg/xrlib) for OpenXR and xrvk as their
  Vulkan renderer. The Swift host adapter connects the app's immersive space to the runtime.
  See the [native demo build instructions](#xrlib-demo)

## Embedded OpenXR on visionOS

OpenXR lets applications share XR code across platforms such as SteamVR, Meta Quest,
Pico and Android XR. An app calls the OpenXR API, and the platform's runtime handles
tracking, input and frame presentation. The Khronos loader usually finds the installed
runtime.

visionOS uses Compositor Services and ARKit and doesn't ship a system OpenXR runtime.
Engines often have a separate visionOS backend, such as Godot's native XR interface.
Unreal includes an engine-integrated
[OpenXRVisionOS wrapper](https://dev.epicgames.com/community/learning/tutorials/1JWr/unreal-engine-apple-vision-pro-quick-start-guide).
Unity uses its Apple visionOS XR plugin for
[Metal rendering through Compositor Services](https://docs.unity3d.com/Packages/com.unity.polyspatial.visionos@3.2/manual/visionOSPlatformOverview.html#metal-rendering-with-compositor-services),
or [PolySpatial for RealityKit rendering](https://docs.unity3d.com/Packages/com.unity.polyspatial.visionos@3.2/manual/visionOSPlatformOverview.html#realitykit-with-polyspatial).

This SDK makes the runtime available independently of an engine. Consumers link the
framework and connect their native host through a public C embedding API. Engine-specific
adapters live outside the runtime, so another integration can reuse it without taking
Godot or another engine as a dependency.

The framework exports the OpenXR entry points directly. There's no installed runtime
for a loader to find.

## How it fits together

```mermaid
flowchart TB
    app["Your app or engine<br/>standard OpenXR code"]
    gfx["Metal, or Vulkan via MoltenVK"]
    subgraph sdk["vision-openxr-sdk"]
        host["Swift host adapter<br/>or Godot addon"]
        runtime["VisionOpenXR.framework<br/>OpenXR runtime"]
    end
    apple["visionOS<br/>Compositor Services and ARKit"]
    app -->|"OpenXR calls"| runtime
    app -->|"renders with"| gfx
    gfx -->|"swapchain images"| runtime
    host -->|"immersive space, immersion changes, pinches"| runtime
    runtime --> apple
    apple --> avp["Apple Vision Pro"]
```

- **VisionOpenXR.framework** is the engine-independent embedded runtime. It exports
  OpenXR functions and `xrGetInstanceProcAddr` directly. Frames go to Compositor Services,
  and head and hand tracking come from ARKit
- **Embedding API** (`vision_openxr.h`) is a small C API alongside OpenXR. The host adapter
  uses it to attach the compositor layer, report immersion changes and forward pinches
- **Swift host adapter** (`Support/*.swift`) connects a SwiftUI `ImmersiveSpace` to the
  embedding API. Compile these sources into your app
- **MoltenVK** is only needed for the Vulkan package, which renders through it onto Metal
- **Godot addon** (`integrations/godot`) provides the host adapter for Godot as a GDExtension

## Getting started

| Backend | SDK directory | Target |
| --- | --- | --- |
| Metal | `sdk/metal/xros` | visionOS 26 or later |
| Vulkan | `sdk/vulkan/xros` | visionOS 27 or later |

Both packages include prebuilt `VisionOpenXR.framework` binaries, and the Vulkan package
also includes `MoltenVK.framework`. You can build against these without the private
runtime source. Prebuilt Godot addon libraries are in `integrations/godot/lib`.

Use Xcode with the matching visionOS SDK, and pick either the Metal or Vulkan framework for your app.

Initialise the Vulkan headers and Godot C++ bindings after cloning:

```sh
git submodule update --init --recursive
```

## Native apps

Use the Khronos OpenXR headers from your engine or native library. Standalone apps can use the [Khronos OpenXR SDK](https://github.com/KhronosGroup/OpenXR-SDK). Use 1.1.65 headers for the full spatial extension set (including mesh tracking and extended plane labels). Query and enable the extensions your app uses.

1. Add `VisionOpenXR.framework` to the app target with **Embed & Sign**
2. For Vulkan, also embed `MoltenVK.framework` and add `third_party/vulkan_headers/include` to your header paths
3. Compile the Swift host adapter sources you need from `Support` in the app target
4. Attach the compositor before creating OpenXR instances, then forward lifecycle and selection events

See the public contracts in `VisionOpenXR.framework/Headers/vision_openxr.h`. Add `NSWorldSensingUsageDescription` to your app's Info.plist, and `NSHandsTrackingUsageDescription` if the app uses hand tracking.

For CMake consumers:

```cmake
set(VISION_OPENXR_BACKEND vulkan)
add_subdirectory(path/to/vision-openxr-sdk)
target_link_libraries(my_app PRIVATE VisionOpenXR::Runtime)
```

Set up framework embedding and signing in the app target yourself.

`LOCAL_FLOOR` is available through OpenXR 1.1 or `XR_EXT_local_floor`.
It uses visionOS's floor-level immersive origin once world tracking is available.
`STAGE` and play-area bounds aren't supported yet.

## Hand tracking

Enable `XR_EXT_hand_tracking` at instance creation and create hand trackers as usual.
`XrSystemHandTrackingPropertiesEXT` reports support only when the app declares
`NSHandsTrackingUsageDescription`. The runtime starts ARKit hand tracking when the first
tracker is created, so the permission prompt appears then rather than at launch.

- Joints are available for the current frame's predicted display time, in OpenXR joint
  conventions, with the palm derived from the middle metacarpal
- Joints report inactive while the session isn't focused or a hand isn't tracked
- Similar to Meta's Quest runtime, Vision OpenXR reports tracking per hand. With a tracked
  hand and base space, every joint is flagged as tracked (including fingertips ARKit infers
  behind other fingers). OpenXR requires valid joint poses while the tracker is active, but
  says “some joint space locations **may** be untracked”. See
  [XrHandJointLocationsEXT](https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XrHandJointLocationsEXT)
- Joint radii are nominal. Linear and angular velocities aren't currently provided
  because ARKit on visionOS doesn't expose them for individual hand joints

## Hand interaction

Enable `XR_EXT_hand_interaction` and suggest bindings for
`/interaction_profiles/ext/hand_interaction_ext`. That profile becomes current when hand
tracking is supported, otherwise the simple controller profile stays current, so suggest
both to keep pinch selection working without the hands usage description.

- Grip, pinch, poke and aim poses, pinch, aim activate and grasp values, and their
  `ready_ext` states are derived from the hand joints each sync
- Aim is a ray from an estimated shoulder through the pinch point, since visionOS
  doesn't expose continuous gaze
- The native pinch counts as a full pinch, so pinches still register when fingertips are occluded
- The pinch pose is stabilised during a native pinch, following the hand's movement from
  where the pinch began
- `grip_surface/pose` is there for apps on OpenXR 1.1, the palm joint moved out to the palm's surface
- ARKit hand tracking starts once the profile is current, so the permission prompt appears
  then, without needing a hand tracker
- Thresholds are nominal hand sizes

## View size and frame pacing

The recommended view size is the display's own, so an app doesn't render more than can be
shown. Enable `XR_META_recommended_layer_resolution` for the size the display wants each
frame and render into a matching part of the swapchain, as on Meta's Quest runtime. The size doesn't move
with the GPU's load.

`xrWaitFrame` wakes the app at the compositor's optimal input time. While frames finish close
to the rendering deadline the runtime starts them a little early, at the cost of slightly
older poses, and eases back once they clear it comfortably.

Enable `XR_EXT_performance_settings` to have a say in that:

- The GPU level decides the early start. Sustained high (the default without a hint) and
  boost get it, sustained low and power savings don't
- Boost also keeps the GPU busy between frames so it doesn't clock down under a light load,
  which costs power and heat
- The CPU level is accepted and changes nothing (visionOS has no call to clock either)
- `XrEventDataPerfSettingsEXT` reports frames missing the rendering deadline and the
  system's thermal state. Compositing stays normal

Set `VXR_FRAME_STATS` in the app's environment for pacing figures on stderr once a second.

Depth swapchains can be `Depth32Float` or `Depth32Float_Stencil8`.

## Planes and the room mesh

Enable `XR_EXT_spatial_entity` (with `XR_EXT_future` and `XR_EXT_spatial_entity_archetypes`)
and the extension for each capability:

| Capability | Extension | ARKit source |
| --- | --- | --- |
| Plane tracking | `XR_EXT_spatial_plane_tracking`, `XR_EXT_spatial_plane_semantic_label2` | Plane detection, horizontal and vertical |
| Mesh tracking | `XR_EXT_spatial_mesh_tracking` | Scene reconstruction with classification |

Both need `NSWorldSensingUsageDescription`. Without it the extensions are still listed but
no capability is enumerated, and if the user refuses world sensing, creating a context
fails with `XR_ERROR_PERMISSION_INSUFFICIENT`.

- Planes are labelled floor, wall, ceiling or table (door and window too with the second
  label extension), the rest uncategorised. A plane lies in X-Y with +Z as its normal
- Each ARKit mesh anchor is one entity with its bounds, triangles and a label per triangle.
  The mesh isn't watertight
- Scene reconstruction only starts once a context asks for the mesh

## Overlay hover

For system hover on panel controls, call `VxrApplicationHost.configureHover` from the
compositor configuration callback. After attachment, check `vxrCompositorSupportsHover`.
Submit the visible overlay rectangles with `vxrCompositorSetHoverRegions` between
`xrBeginFrame` and `xrEndFrame`, using OpenXR LOCAL coordinates and stable identifiers.
Supply them every frame, leaving out disabled controls.

This optional SDK API is separate from OpenXR. The system applies hover without exposing
gaze data. Rectangles act as overlays without scene-depth occlusion, so use them for
panel UI. Selection and dragging continue through standard OpenXR actions.

For scrollable lists, avoid overlapping row and whole-list hover targets. Competing
targets can cause broad list highlighting and unreliable selection.

- Submit individual visible row rectangles, clipped to the list viewport
- Leave the whole-list rectangle out of system hover when its rows supply targets
- Keep the list background in the app's OpenXR hit testing for dragging through gaps
- A console without selectable rows can use its scroll area as a hover target

The app chooses these targets. The SDK doesn't know which rectangles represent rows,
scroll backgrounds or other UI controls.

## xrlib demo

From `xrlib-demos/demo-06_gltfxr`, with this repo checked out alongside
xrlib-demos as `vision-openxr-sdk` and the demos' submodules initialised:

```sh
cmake -S . -B build/visionos -G Xcode \
  -DCMAKE_SYSTEM_NAME=visionOS \
  -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=27.0 \
  -DVISION_OPENXR_SDK="$PWD/../../vision-openxr-sdk" \
  -DAPPLE_TEAM=YOUR_TEAM_ID
cmake --build build/visionos --config Release
```

## Godot

See [Godot integration](integrations/godot/README.md) for building the addon and exporting
a project. It needs the [Godot fork](https://github.com/1runeberg/godot/tree/pub/final)
with the visionOS OpenXR runtime host hook.

## Licence

Apache 2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Third-party notices are included with the packages.

## Connect with me here:

- GitHub: https://github.com/1runeberg
- Website: http://runeberg.io
- Bluesky: https://runeberg.social
- Twitter: https://twitter.com/1runeberg
- YouTube: https://www.youtube.com/@1RuneBerg
