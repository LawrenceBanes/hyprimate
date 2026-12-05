# Targeted movement engineering report

## Baseline

- Upstream baseline: `JustinBacher/hyprimate` main at `3535589f4d893892560f19c39b7e9d038a90acb7` (2026-12-04).
- Host: Hyprland `0.57.0`, commit `d55a55d72a2ecfbb31b875b0b45c27559ce86691`, plugin ABI `d55a55d72a2ecfbb31b875b0b45c27559ce86691_aq_0.16_hu_0.14_hg_0.5_hc_0.1_hlg_0.6`.
- Toolchain: GCC 16.2.1, CMake 4.5.0, Ninja 1.13.2.
- Existing install: manually installed `/home/larry/.local/lib/hypr/hyprimate.so`, currently unloaded. It was left untouched.
- Upstream build adjustment: include `ContinuationConsumer.cpp` unconditionally in `shader-gles`; upstream only included it when optional WASM was enabled, so the ordinary plugin target failed to link.

## Behavior and implementation

`window.movement.scope` is generated from `config/settings.json`, with validated values `all`, `targeted`, and `dragged`. The default remains `all`. Scope admission occurs in mapped-motion classification, before a movement style is acquired. Workspace transitions continue to follow `window.movement.workspace_movement`. Drag intent comes from the live Hyprland drag controller target after its drag threshold is reached. Keyboard target intent is recorded at the `Config::Actions` boundary for directional move, directional swap, group move, absolute/relative move, and resize dispatchers. The target reference is weak, expires after 750 ms without geometry motion, is consumed on observed movement, and is cleared when the window reference is forgotten. Existing acquired movement styles continue their settling after intent is consumed.

The existing open and close paths and the style implementations are not changed. Passive tiled neighbors have no dispatcher or drag intent, so their geometry motion is rejected in `targeted` and `dragged` scopes and falls through to Hyprland rendering.

## Validation

Automated checks run on this branch:

```sh
cmake --build build-targeted --target update-config
cmake --build build-targeted --target hyprimate window-tracker-tests window-animations-tests -j4
ctest --test-dir build-targeted --output-on-failure -R 'window-(tracker|animations)-tests'
```

`update-config` completed, the normal plugin target passed its Hyprland import/symbol check, and both `window-tracker-tests` and `window-animations-tests` passed under CTest (2/2). The scope predicate has unit coverage for default compatibility, no-intent passive motion, targeted keyboard/drag intent, dragged-only behavior, and workspace-policy preservation. Host-specific mouse/dispatcher integration and visual rendering still require operator validation in a live compositor; this report does not claim those visual checks passed.

## Reversible operator validation

The candidate is staged at `~/.local/lib/hypr/hyprimate-targeted.so`; its SHA-256 matches `build-targeted/hyprimate.so`. The existing `/home/larry/.local/lib/hypr/hyprimate.so` remains unchanged. Recreate the staged copy after a rebuild with:

```sh
install -m 0644 build-targeted/hyprimate.so ~/.local/lib/hypr/hyprimate-targeted.so
```

This does not overwrite `hyprimate.so` or load a plugin. For a live test, load the staged candidate and set the scope:

```sh
hyprctl plugin load ~/.local/lib/hypr/hyprimate-targeted.so
hyprctl keyword plugin:hyprimate:window:movement:scope targeted
```

Use `dragged` to test mouse-only scope, and `all` to compare with the original behavior. Restore/unload with:

```sh
hyprctl plugin unload ~/.local/lib/hypr/hyprimate-targeted.so
rm ~/.local/lib/hypr/hyprimate-targeted.so
```

Do not load both Hyprimate builds at once. Plugin loading/unloading and live configuration changes do not require restarting Hyprland. The operator should use three tiled windows and check: drag A; move A with an existing keyboard dispatcher; open/close a window; explicitly resize; change workspace with workspace movement disabled; compare `all`. Verify config acceptance with `hyprctl configerrors`.

## Unsubmitted pull request

**Title:** Add selective window movement scopes

**Description:**

Adds an opt-in movement scope so intentional mouse and keyboard window movement can receive Hyprimate effects while passive tiling reflows remain native Hyprland animations. The default `all` preserves existing behavior; `targeted` marks the moved/resized dispatcher target or active drag target, and `dragged` admits only active pointer manipulation. Intent is tied to weak window references, expires if no matching geometry update arrives, and does not suppress the selected window's acquired settling animation. Workspace movement remains controlled by the existing workspace setting.

Includes generated configuration documentation, core scope regression tests, a build fix for the non-WASM shader consumer, and this report. Automated test results and ABI build status must be added after final validation. Live visual checks remain pending operator confirmation.

**Not submitted.** Submit only after the operator has visually validated the candidate and approved PR submission.
