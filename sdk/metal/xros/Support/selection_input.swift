// Copyright 2026-27 Rune Berg
// SPDX-License-Identifier: Apache-2.0

import CompositorServices
import SwiftUI
import VisionOpenXR

/// Forward compositor pinches through one adapter per attached host
/// Disable on scene inactivity and before detaching or replacing the host
@MainActor
final class VxrSelectionInput {
    private var enabled_ = false

    private struct Gesture {
        var hand: UInt32
        var ray: VxrSelectionRay
    }

    private var gestures_: [SpatialEventCollection.Event.ID: Gesture] = [:]

    /// Report whether the app can deliver spatial events. Returns an XrResult value
    /// Input availability alone does not grant session focus
    @discardableResult
    func setEnabled(_ enabled: Bool) -> Int32 {
        guard enabled != enabled_ else { return 0 }

        gestures_.removeAll()
        let result = vxrCompositorSetInputEnabled(enabled ? 1 : 0)
        enabled_ = enabled && result >= 0

        return result
    }

    /// Forward indirect pinches through OpenXR aim actions
    /// Unknown chirality takes a free slot, preferring right (extra events are ignored)
    /// Return the first transport error while continuing to process releases
    @discardableResult
    func consume(_ events: SpatialEventCollection) -> Int32 {
        guard enabled_ else { return 0 }

        var result: Int32 = 0

        for event in events {
            guard event.kind == .indirectPinch else { continue }

            let phase: UInt32 = event.phase == .active ? 0 : (event.phase == .ended ? 1 : 2)
            let devicePosition = event.inputDevicePose.map {
                SIMD3<Float>(Float($0.pose3D.position.x), Float($0.pose3D.position.y), Float($0.pose3D.position.z))
            }

            if gestures_[event.id] == nil {
                guard phase == 0, let ray = event.selectionRay else { continue }

                let preferred: UInt32 = event.chirality == .left ? 0 : 1
                let used = gestures_.values.map(\.hand)
                let hand: UInt32

                if !used.contains(preferred) {
                    hand = preferred
                } else if event.chirality != .left && event.chirality != .right,
                    !used.contains(1 - preferred)
                {
                    hand = 1 - preferred
                } else {
                    continue
                }

                let origin = SIMD3<Float>(Float(ray.origin.x), Float(ray.origin.y), Float(ray.origin.z))
                let direction = SIMD3<Float>(Float(ray.direction.x), Float(ray.direction.y), Float(ray.direction.z))
                gestures_[event.id] = Gesture(
                    hand: hand,
                    ray: VxrSelectionRay(origin: origin, direction: direction, devicePosition: devicePosition))
            }

            guard var gesture = gestures_[event.id] else { continue }

            let origin = gesture.ray.move(devicePosition: devicePosition)
            gestures_[event.id] = gesture

            let originValues = [origin.x, origin.y, origin.z]
            let direction = gesture.ray.direction
            let directionValues = [direction.x, direction.y, direction.z]
            let eventResult = originValues.withUnsafeBufferPointer { originBuffer in
                directionValues.withUnsafeBufferPointer { directionBuffer in
                    vxrCompositorSubmitSelection(
                        gesture.hand, phase, originBuffer.baseAddress, directionBuffer.baseAddress)
                }
            }

            if phase != 0 {
                gestures_.removeValue(forKey: event.id)
            }

            if result == 0 && eventResult < 0 {
                result = eventResult
            }
        }

        return result
    }
}

/// Gesture-scoped pointing ray translated by hand movement after the initial pinch
/// Keep the initial direction so changing gaze doesn't retarget an active drag
struct VxrSelectionRay {
    private let initialOrigin: SIMD3<Float>
    let direction: SIMD3<Float>
    private var initialDevicePosition: SIMD3<Float>?
    private var lastOrigin: SIMD3<Float>

    init(origin: SIMD3<Float>, direction: SIMD3<Float>, devicePosition: SIMD3<Float>?) {
        initialOrigin = origin
        self.direction = direction

        if let position = devicePosition, position.x.isFinite && position.y.isFinite && position.z.isFinite {
            initialDevicePosition = position
        }

        lastOrigin = origin
    }

    mutating func move(devicePosition: SIMD3<Float>?) -> SIMD3<Float> {
        guard let position = devicePosition else { return lastOrigin }
        guard position.x.isFinite && position.y.isFinite && position.z.isFinite else { return lastOrigin }

        guard let initialDevicePosition else {
            self.initialDevicePosition = position
            return lastOrigin
        }

        lastOrigin = initialOrigin + position - initialDevicePosition
        return lastOrigin
    }
}
