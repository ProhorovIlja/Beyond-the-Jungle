# Traversal Lab

Independent original Godot 4.8 playground for character movement, physics, collision,
checkpoint and completion logic. Uses only generated primitives, not retail data.

Run from repository root:

```sh
godot --path traversal-lab
godot --headless --path traversal-lab -- --self-test
godot --headless --path traversal-lab -- --route-test
```

- WASD / arrows or left stick: move. Space / gamepad south button: jump.
- R / gamepad north button: respawn; after completion, restart.
- Collect all three tokens and reach the blue exit. The green checkpoint retains
  collected tokens after falling.
- Self-test checks collision, jump, triggers, fall recovery, duplicate collection,
  exit locking and restart. Route-test traverses the entire course through actual
  physics and movement input without teleporting.
- Verified on Godot 4.8 Linux headless; physical controller and Windows export
  have not been independently tested.
