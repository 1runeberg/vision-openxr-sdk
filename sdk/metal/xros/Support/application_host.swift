// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

import CompositorServices
import Observation
import SwiftUI
import UIKit
import VisionOpenXR

/// Optional host for apps whose OpenXR scene owns their controls and exit action
/// Compile with immersion_host.swift and selection_input.swift from this SDK
@MainActor
@Observable
final class VxrApplicationHost {
    private let immersion_ = VxrImmersionHost()
    private let input_ = VxrSelectionInput()
    private var attached_ = false
    private var generation_: UInt64 = 0
    private var active_ = true
    private var openingStyle_: any ImmersionStyle = .full

    /// End the process after closing its scenes (visionOS normally suspends it for reuse)
    var exitsOnFinish = false

    var immersionStyle: any ImmersionStyle {
        get { immersion_.immersionStyle }
        set { immersion_.immersionStyle = newValue }
    }

    /// Enable optional system hover for overlay regions submitted through the SDK
    nonisolated static func configureHover(
        capabilities: LayerRenderer.Capabilities, configuration: inout LayerRenderer.Configuration
    ) {
        if capabilities.supportedTrackingAreasFormats.contains(.r8Uint) {
            configuration.trackingAreasFormat = .r8Uint
            configuration.trackingAreasUsage = [.renderTarget, .shaderRead]
        }
    }

    /// Attach before creating an OpenXR instance, then use select/aim actions for input
    /// Keep this host alive until the OpenXR client returns and releases its resources
    func attach(_ layer: LayerRenderer) -> Int32 {
        let result = immersion_.attach(layer)
        guard result >= 0 else { return result }

        input_.setEnabled(false)
        generation_ &+= 1
        let generation = generation_
        attached_ = true
        openingStyle_ = immersion_.immersionStyle
        layer.onSpatialEvent = { [weak self] events in
            Task { @MainActor in
                guard let self, self.attached_, self.generation_ == generation else { return }

                self.input_.consume(events)
            }
        }

        return input_.setEnabled(active_)
    }

    /// Forward scene activity (deactivation clears queued input)
    func setActive(_ active: Bool) {
        active_ = active
        input_.setEnabled(attached_ && active)
    }

    /// Forward the compositor's observed immersion amount
    @discardableResult
    func reportImmersion(_ amount: Double?) -> Int32 {
        immersion_.reportImmersion(amount)
    }

    /// Call only after the client handles OpenXR EXITING and releases its resources
    /// Pass the app's dismissImmersiveSpace action to prevent visionOS reopening the space
    func finish(_ dismissSpace: DismissImmersiveSpaceAction) async {
        if attached_ {
            immersion_.immersionStyle = openingStyle_
        }

        attached_ = false
        input_.setEnabled(false)
        vxrCompositorSetActive(0)
        vxrCompositorDetach()
        await dismissSpace()

        // Close anything the dismiss left open, such as scenes for a space that never opened
        for session in UIApplication.shared.openSessions {
            UIApplication.shared.requestSceneSessionDestruction(session, options: nil) { error in
                print("Couldn't close OpenXR application scene: \(error)")
            }
        }

        if exitsOnFinish {
            exit(0)
        }
    }

    /// Poll native hosting on the render thread between OpenXR frames
    nonisolated static func poll(_ layer: LayerRenderer) -> Bool {
        if layer.state == .paused {
            vxrCompositorSetActive(0)
            layer.waitUntilRunning()
        }

        if layer.state == .invalidated {
            vxrCompositorSetActive(0)
            return false
        }

        vxrCompositorSetActive(1)
        return true
    }
}
