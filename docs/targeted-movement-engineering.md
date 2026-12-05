# Targeted movement engineering report

## Baseline

- Upstream baseline: `JustinBacher/hyprimate` main at `3535589f4d893892560f19c39b7e9d038a90acb7` (2026-12-04).
- Host: Hyprland `0.57.0`, commit `d55a55d72a2ecfbb31b875b0b45c27559ce86691`, plugin ABI `d55a55d72a2ecfbb31b875b0b45c27559ce86691_aq_0.16_hu_0.14_hg_0.5_hc_0.1_hlg_0.6`.
- Toolchain: GCC 16.2.1, CMake 4.5.0, Ninja 1.13.2.
- Existing install: manually installed `/home/larry/.local/lib/hypr/hyprimate.so`, currently unloaded. It was left untouched.
- Upstream build adjustment: include `ContinuationConsumer.cpp` unconditionally in `shader-gles`; upstream only included it when optional WASM was enabled, so the ordinary plugin target failed to link.

## Behavior and implementation

`window.movement.scope` is generated from `config/settings.json`, with validated values `all`, `targeted`, and `dragged`. The default remains `all`. Scope admission gates both mapped-motion classification and the fallback movement-style acquisition path before a movement style can be acquired. Workspace transitions continue to follow `window.movement.workspace_movement`. Drag intent comes from the live Hyprland drag controller target after its drag threshold is reached. Keyboard target intent is recorded at the `Config::Actions` boundary for directional and absolute/relative moves, directional and direct swaps, swap-next, group moves and reorders, and resize dispatchers. Those hooks use typed function addresses from the installed headers. The target lease keeps a weak window reference, expires after 750 ms without geometry motion, is consumed on observed movement, and is cleared when its context changes or the window reference is forgotten. Existing acquired movement styles continue their settling after intent is consumed.

The existing open and close paths and the style implementations are not changed. Passive tiled neighbors have no dispatcher or drag intent, so their geometry motion is rejected in `targeted` and `dragged` scopes and falls through to Hyprland rendering.

## Validation

Automated checks run on this branch:

```sh
cmake --build build-targeted --target update-config
cmake --build build-targeted --target hyprimate window-tracker-tests window-animations-tests -j4
ctest --test-dir build-targeted --output-on-failure -R 'window-(tracker|animations)-tests'
```

`update-config` completed, the normal plugin target passed its Hyprland import/symbol check, and both `window-tracker-tests` and `window-animations-tests` passed under CTest (2/2) after the workspace-motion scope fix. Tests cover default `all` compatibility, preserving workspace motion when enabled, honoring `workspace_movement=false`, target versus passive windows through mapped animation acquisition, target versus passive resizing, settling ownership after intent consumption, targeted keyboard/drag intent, and dragged-only behavior. Lease tests exercise explicit cancellation, timeout, workspace changes, replacement identities, weak-reference destruction, consumption, and window-forget cleanup. Animation-level regressions cover both the fallback acquisition path and multi-window workspace motion. Keyboard dispatcher and visual rendering checks were also run live as listed below; actual mouse-drag integration remains unverified.

Live checks were performed in the running Hyprland session without restarting it. The candidate is staged for operator retest with smoke style and `targeted` scope, but is currently unloaded at the operator's request; wobble is enabled and `hyprctl configerrors` is empty. The installed `hyprimate.so` hash remains `b3982602e9165f11b0f0ead7727e2ba1d33dcdf9bb53a52d0490da9f862e72a9`; the staged candidate hash is `5c55c02118ff711dc3df835b2b7498572b1c317ec2f61e4a9983a5b4391853d6`.

Initial visual results with three colored tiled test windows and the smoke style, before the workspace-motion scope fix:

- `targeted`: with lifecycle effects disabled for the movement sample, the active blue window smoked during a keyboard tile move while the green neighbor reflowed as a normal rectangular surface. Keyboard resize also showed smoke on the dispatched target while other tiled windows reflowed as rectangles. A repeat check after fixing the fallback acquisition path confirmed that a tile swap deforms only the explicitly dispatched window.
- `all`: keyboard moves showed the original broad deformation on the target and reflowing neighbors.
- `dragged`: a keyboard move did not produce movement smoke.
- Opening and closing a temporary window retained lifecycle effects while its reflowing neighbors remained plain.
- With `workspace_movement=false`, switching between test workspaces showed native workspace sliding without movement smoke.
- The plugin configuration was accepted with no `hyprctl configerrors` output.

The operator-provided recording showed smoke over content in neighboring windows during the preview. Source review found that the movement-scope helper allowed any workspace motion to bypass `targeted` and `dragged`. Since `window.movement.workspace_movement` defaults to true, workspace-offset motion could admit passive tiled windows. The scope gate now applies to workspace motion too: `all` retains legacy workspace behavior, while `targeted` and `dragged` require per-window intent. A mapped-animation regression covers a multi-window workspace slide under `targeted`. The corrected build is staged, but remains unloaded at the operator's request; that visual result is not yet confirmed. The installed-header audit also extended dispatcher coverage to direct swaps and group movement/reordering actions, and the latest build passed the ABI symbol check and both focused CTest suites.

The live mouse-drag case remains unverified. `/dev/uinput` is absent. Although the Wayland virtual-pointer manager was advertised, a synthetic drag did not remain on the isolated test workspace and was stopped; it is not counted as a pass. Automated scope tests cover dragged-intent policy, but that does not replace live mouse validation. Monitor/workspace mismatch, expiry, identity replacement, destruction, consumption, and cleanup have helper-level coverage. The complete end-to-end matrix requested in the mission is not yet demonstrated.

## Reversible operator validation

The candidate is staged at `~/.local/lib/hypr/hyprimate-targeted.so`; its SHA-256 matches `build-targeted/hyprimate.so`. The existing `/home/larry/.local/lib/hypr/hyprimate.so` remains unchanged. Recreate the staged copy after a rebuild with:

```sh
install -m 0644 build-targeted/hyprimate.so ~/.local/lib/hypr/hyprimate-targeted.so
```

This does not overwrite `hyprimate.so` or load a plugin. For a live test, load the staged candidate, set the smoke style and scope, then disable wobble. Loading the plugin can reapply the saved wobble setting, so turn wobble off after loading:

```sh
hyprctl plugin load ~/.local/lib/hypr/hyprimate-targeted.so
hyprctl eval 'hl.config({ plugin = { hyprimate = { window = { style = "smoke", movement = { scope = "targeted" } } } } })'
hyprctl eval 'hl.config({ decoration = { wobble = { enabled = false } } })'
```

Use `dragged` to test active pointer movement, and `all` to compare with the original behavior. If changing settings reloads the plugin, disable wobble again after that reload.

Restore/unload with:

```sh
hyprctl plugin unload ~/.local/lib/hypr/hyprimate-targeted.so
hyprctl eval 'hl.config({ decoration = { wobble = { enabled = true } } })'
```

Do not load both Hyprimate builds at once. Plugin loading/unloading and live configuration changes do not require restarting Hyprland. The operator should still validate a real mouse drag across three tiled windows, then confirm with their own workspace and keybindings. The staged candidate can be removed with `rm ~/.local/lib/hypr/hyprimate-targeted.so` after testing. Verify config acceptance with `hyprctl configerrors`.

## Unsubmitted pull request

**Title:** Add selective window movement scopes

**Description:**

Adds an opt-in movement scope so intentional mouse and keyboard window movement can receive Hyprimate effects while passive tiling reflows remain native Hyprland animations. The default `all` preserves existing behavior, including workspace slides when enabled; `targeted` marks only the moved/resized dispatcher target or active drag target and leaves incidental workspace slides native, while `dragged` admits only active pointer manipulation. Intent is tied to weak window references, expires if no matching geometry update arrives, and does not suppress the selected window's acquired settling animation.

Includes generated configuration documentation, scope regression tests, a build fix for the non-WASM shader consumer, and this report. The candidate builds against the installed ABI; automated test results and the live visual checks recorded above are documented. Live mouse-drag validation remains pending.

**Not submitted.** Submit only after the operator has visually validated the mouse-drag behavior and approved PR submission.
