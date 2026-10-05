# vision-openxr-sdk

An experimental, engine-independent [OpenXR](https://www.khronos.org/openxr/) SDK for
Apple Vision Pro. It provides an embedded OpenXR runtime for visionOS, with Metal
and Vulkan support through MoltenVK. Apps and engines can connect their existing
OpenXR code to it.

The runtime and native host adapters are reusable across engines and native apps.
The Godot and xrlib samples use the same runtime through separate integrations.
Each app keeps its own renderer, scene and UI.

It currently implements a small subset of OpenXR on top of Compositor Services and ARKit
and is a proof of concept, not a complete or conformant OpenXR runtime:

- Metal, and Vulkan through [MoltenVK](https://github.com/KhronosGroup/MoltenVK)
- OpenXR sessions, spaces, swapchains and select/aim input from pinches
- Mixed and full immersion through OpenXR environment blend modes
- Optional system hover for panel UI, without exposing gaze data
- Samples using an established engine (Godot) and a native C++ library (xrlib)

Each integration needs a visionOS build, a supported graphics backend and a native immersive-space host.
The SDK supplies host adapters and a reference addon for Godot. See [Getting started](#getting-started) for setup.

## Samples

Two integrations demonstrate reuse of the runtime across an engine and a native app:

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

- **Godot** reuses its own OpenXR backend and Metal renderer. The addon plugs the host into
  a small hook in the [Godot fork](https://github.com/1runeberg/godot/tree/pub/final), so the engine has no vision-openxr code. See
  [Godot integration](integrations/godot/README.md)
- **[xrlib](https://github.com/1runeberg/xrlib)** is a native C++ OpenXR library, with xrvk as its Vulkan renderer. The
  [xrlib demos](https://github.com/1runeberg/xrlib-demos) build for Vision Pro with the Vulkan
  package and the Swift host adapter. See the [xrlib demo](#xrlib-demo) below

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
  and head tracking comes from ARKit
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

Initialise the pinned headers after cloning:

```sh
git submodule update --init --recursive
```

## Native apps

1. Add `VisionOpenXR.framework` to the app target with **Embed & Sign**
2. For Vulkan, also embed `MoltenVK.framework` and add `third_party/vulkan_headers/include` to your header paths
3. Compile the Swift host adapter sources you need from `Support` in the app target
4. Attach the compositor before creating OpenXR instances, then forward lifecycle and selection events

See the public contracts in `VisionOpenXR.framework/Headers/vision_openxr.h`. Add `NSWorldSensingUsageDescription` to your app's Info.plist.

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
