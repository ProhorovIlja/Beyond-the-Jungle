# Native engine harness
Separate from diagnostic prototype. Godot 4 project with proposed 60 Hz engine physics callback, Rust BtjSession through ClassDB, fail-closed missing extension behavior, F8 presentation-state toggle (no visual assets switched yet). Requires compiled adapter and matching .gdextension descriptor; neither installed nor tested. Existing tools/prepare_scene.py produces diagnostic OBJ assets with unverified coordinate conventions; do not treat them as production collision. Next validate conversion to glTF and original transforms, then integrate level resources. References https://docs.godotengine.org/en/stable/tutorials/assets_pipeline/importing_3d_scenes/index.html and https://godot-rust.github.io/book/intro/hello-world.html (documentation references, not verified in this stage). No proprietary assets committed. No background tasks.

## Generic campaign runtime

`campaign_runtime.gd` coordinates the campaign state, disk saves, and actual Godot scene nodes supplied by an authorized original project. Configure it with a unique campaign ID, ordered stage IDs, a trusted factory, a writable save directory, and a profile. The synchronous factory returns a detached Node for the given stage (empty ID requests an ending) or null for a load failure. Checkpoint-capable scenes implement `has_checkpoint(id)` and `restore_checkpoint(id)`; restore runs before attachment. The active gameplay scene calls `complete_stage(self)` when its own conditions are met, or `checkpoint_reached(self, id)` at a verified checkpoint. The runtime persists on successful transitions, rejects stale callbacks, preserves active state on load failure, and exposes `last_save_ok()` / `retry_save()` for disk-write failures. Factory code must not free itself or the runtime during scene installation. A single writer must own the profile; no multiplayer sync or original retail scene integration is included.

PowerShell, from repository root with Godot 4.8 available on PATH:

```powershell
godot --headless --path native/game --script res://tests/campaign_session_smoke.gd
if ($LASTEXITCODE -ne 0) { throw 'Campaign session regression failed' }
godot --headless --path native/game --script res://tests/campaign_save_store_smoke.gd
if ($LASTEXITCODE -ne 0) { throw 'Campaign save regression failed' }
godot --headless --path native/game --script res://tests/campaign_runtime_smoke.gd
if ($LASTEXITCODE -ne 0) { throw 'Campaign runtime regression failed' }
```

The runtime harness uses only synthetic stage nodes. Passing it is not proof of actual game playability.
