// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

import CompositorServices
import Foundation
import SwiftUI
import VisionOpenXR

@MainActor
private final class GodotHost {
    static let shared = GodotHost()
    let immersion = VxrImmersionHost()
    let input = VxrSelectionInput()
    var attached = false
    var generation: UInt64 = 0
    var sceneActive = false
}

private nonisolated(unsafe) var requestImmersion: (@convention(c) (Int32) -> Void)?

@_cdecl("vxr_godot_set_request_immersion")
func vxrGodotSetRequestImmersion(_ request: (@convention(c) (Int32) -> Void)?) {
    requestImmersion = request
}

@_cdecl("vxr_godot_configure_layer")
func vxrGodotConfigureLayer(
    _ context: UnsafeMutableRawPointer?, _ capabilities: UnsafeRawPointer?, _ configuration: UnsafeMutableRawPointer?
) {
    guard let capabilities, let configuration else { return }

    let caps = capabilities.assumingMemoryBound(to: LayerRenderer.Capabilities.self).pointee
    let config = configuration.assumingMemoryBound(to: LayerRenderer.Configuration.self)
    config.pointee.depthFormat = .depth32Float
    config.pointee.colorFormat = .bgra8Unorm_srgb
    config.pointee.isFoveationEnabled = false
    config.pointee.defaultDepthRange = SIMD2<Float>(.infinity, 0.1)
    config.pointee.layout = caps.supportedLayouts(options: []).contains(.dedicated) ? .dedicated : .layered

    if caps.supportedTrackingAreasFormats.contains(.r8Uint) {
        config.pointee.trackingAreasFormat = .r8Uint
        config.pointee.trackingAreasUsage = [.renderTarget, .shaderRead]
    }
}

@_cdecl("vxr_godot_attach")
func vxrGodotAttach(_ context: UnsafeMutableRawPointer?, _ layerRenderer: UnsafeMutableRawPointer?, _ immersion: Double)
    -> Bool
{
    guard let layerRenderer else { return false }

    return MainActor.assumeIsolated {
        let host = GodotHost.shared
        let layer = Unmanaged<LayerRenderer>.fromOpaque(layerRenderer).takeUnretainedValue()

        // Godot owns the ImmersiveSpace style binding, so requests go back through the engine
        host.immersion.immersionStyle = immersion == 0 ? .mixed : .full
        host.immersion.requestImmersion = { style in
            requestImmersion?(style is MixedImmersionStyle ? 0 : 1)
        }

        let result = host.immersion.attach(layer)
        guard result >= 0 else {
            NSLog("VisionOpenXR attach failed: %d", result)
            return false
        }

        host.input.setEnabled(false)
        host.generation &+= 1
        let generation = host.generation
        host.attached = true
        layer.onSpatialEvent = { events in
            Task { @MainActor in
                let current = GodotHost.shared
                guard current.attached, current.generation == generation else { return }

                current.input.consume(events)
            }
        }
        host.input.setEnabled(host.sceneActive)

        return true
    }
}

@_cdecl("vxr_godot_set_rendering")
func vxrGodotSetRendering(_ context: UnsafeMutableRawPointer?, _ rendering: Bool) {
    vxrCompositorSetActive(rendering ? 1 : 0)
}

@_cdecl("vxr_godot_set_scene_active")
func vxrGodotSetSceneActive(_ context: UnsafeMutableRawPointer?, _ active: Bool) {
    MainActor.assumeIsolated {
        let host = GodotHost.shared
        host.sceneActive = active
        host.input.setEnabled(host.attached && active)
    }
}

@_cdecl("vxr_godot_report_immersion")
func vxrGodotReportImmersion(_ context: UnsafeMutableRawPointer?, _ amount: Double) {
    MainActor.assumeIsolated {
        _ = GodotHost.shared.immersion.reportImmersion(amount < 0 ? nil : amount)
    }
}

@_cdecl("vxr_godot_detach")
func vxrGodotDetach(_ context: UnsafeMutableRawPointer?) {
    MainActor.assumeIsolated {
        let host = GodotHost.shared
        host.attached = false
        host.input.setEnabled(false)
    }

    vxrCompositorSetActive(0)
    vxrCompositorDetach()
}
