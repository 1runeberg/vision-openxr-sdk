# Godot integration

The `vision-openxr` addon runs Godot's OpenXR backend on Vision Pro with this SDK.

- Static GDExtension that attaches the runtime to Godot's Compositor Services layer and
  forwards pinch selection
- `VisionOpenXRBridge` singleton for overlay hover, `set_hover_regions()` takes an array of
  `id`, `transform` and `size` dictionaries in play-space metres
- Export plugin that embeds `VisionOpenXR.framework` and adds the linker flags and usage
  descriptions, including the hands usage description when the project enables
  **XR > OpenXR > Extensions > Hand Tracking** or **Hand Interaction Profile**
- macOS editor stub so the editor loads the project without errors

It needs the Godot fork with the visionOS OpenXR runtime host hook. The prebuilt addon libraries are included in `lib`, alongside their licence and
package manifest. They're built against the Godot 4.8 development API recorded in the
manifest.

## Godot template

Build a device template from the Godot checkout:

```sh
scons platform=visionos arch=arm64 target=template_debug debug_symbols=no sdl=no
```

## Export

From this repo, install the prebuilt addon and write a visionOS preset:

```sh
python3 integrations/godot/prepare_export.py \
  --godot /path/to/godot \
  --project /path/to/your-project \
  --team YOUR_APPLE_TEAM_ID
```

This creates a debug export template, installs `addons/vision-openxr` and updates the
**Vision Pro OpenXR** preset. Other presets are kept, and the previous config is saved
as `export_presets.cfg.bak` beside the project.
To update only the addon, run `install_addon.py --project /path/to/your-project`.

Enable **Vision OpenXR** in Project Settings > Plugins, then select your Vision Pro in Remote
Deploy. Use the editor built from the same Godot fork. The addon currently supports debug
exports only.

For hand tracking, enable **XR > OpenXR > Extensions > Hand Tracking** in Project Settings.
Godot then creates `XRHandTracker` instances for `XRHandModifier3D` and related nodes, and
the export adds the hands usage description visionOS needs for its permission prompt.
Also enable **Hand Interaction Profile** to bind actions to the
`/interaction_profiles/ext/hand_interaction_ext` profile for pinch, poke, grasp and hand-ray aim.

## Rebuild the addon

If your fork's extension API differs, rebuild the addon with the matching editor. This uses
the public SDK frameworks and the sources in this repo:

```sh
git submodule update --init third_party/godot-cpp
python3 integrations/godot/extension/build.py --godot-editor /path/to/godot/bin/godot.macos.editor.arm64
```

The build uses the OpenXR headers in the editor's Godot checkout. Pass `--openxr-include /path/to/include` if your editor is installed elsewhere.

Pass `--extension-build integrations/godot/extension/build` to `prepare_export.py` or
`install_addon.py` to use the rebuilt libraries. Pass `--godot-editor` again whenever the
engine's extension API changes.
