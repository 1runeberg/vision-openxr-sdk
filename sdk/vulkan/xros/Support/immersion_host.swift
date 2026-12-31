// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

import CompositorServices
import Observation
import SwiftUI
import VisionOpenXR

/// Keep this host alive until detachment and completion of queued main-actor work
/// OpenXR clients request blend-mode changes through xrEndFrame
@MainActor
@Observable
final class VxrImmersionHost {

    /// Bind the app's ImmersiveSpace to this style, allowing both .full and .mixed
    var immersionStyle: any ImmersionStyle = .full

    /// Optional, for engines that own the ImmersiveSpace style binding themselves
    /// Called on the main actor after a runtime request updates immersionStyle
    @ObservationIgnored var requestImmersion: ((any ImmersionStyle) -> Void)?

    /// Attach before creating OpenXR instances and check the returned XrResult
    /// Requires BGRA8Unorm_sRGB, Depth32Float, no foveation and a matching immersion style
    func attach(_ layerRenderer: LayerRenderer) -> Int32 {
        var configuration = VxrCompositorConfiguration()
        configuration.structSize = UInt32(MemoryLayout<VxrCompositorConfiguration>.size)
        configuration.initialEnvironmentBlendMode = immersionStyle is MixedImmersionStyle ? 3 : 1
        configuration.context = Unmanaged.passUnretained(self).toOpaque()
        configuration.requestImmersion = { mode, context in
            guard let context else { return }

            let host = Unmanaged<VxrImmersionHost>.fromOpaque(context).takeUnretainedValue()

            // xrEndFrame may run on the main thread, so dispatch asynchronously
            Task { @MainActor in
                let style: any ImmersionStyle = mode == 3 ? .mixed : .full
                host.immersionStyle = style
                host.requestImmersion?(style)
            }
        }

        return vxrCompositorAttach(
            UInt32(VXR_EMBEDDING_ABI_VERSION),
            Unmanaged.passUnretained(layerRenderer).toOpaque(),
            &configuration
        )
    }

    /// Forward onImmersionChange's observed amount (intermediate or nil remains unknown)
    @discardableResult
    func reportImmersion(_ amount: Double?) -> Int32 {
        vxrCompositorReportImmersion(amount == 0 ? 3 : (amount == 1 ? 1 : 0))
    }
}
