# Traversal Lab

Independent original Godot 4.8 playground for character movement, physics, collision,
checkpoints, moving platforms, hazards and course completion. Uses only generated
primitives, not retail data.

Run from repository root:

```sh
godot --path traversal-lab
godot --path traversal-lab res://mechanics.tscn
godot --headless --path traversal-lab -- --self-test
godot --headless --path traversal-lab -- --route-test
godot --headless --path traversal-lab res://mechanics.tscn -- --mechanics-test
godot --headless --path traversal-lab --script res://transition_test.gd
```

- WASD / arrows or left stick: move. Space / gamepad south button: jump.
- R / gamepad north button: respawn; after completion, restart.
- N / Start after completion: switch to the next course.
- Collect all three tokens and reach the blue exit. The green checkpoint retains
  collected tokens after falling or touching a red hazard.
- Second course: jump aboard the orange shuttle during its near stop, ride until
  its far stop, jump off and navigate around the red hazard.

Tests:
- Self-test checks collision, jump, triggers, fall recovery, duplicate collection,
  exit locking and restart.
- Route-test traverses the first course with movement and jump inputs only.
- Mechanics-test uses movement input to board, ride and leave the shuttle, verifies
  checkpoint recovery from a deliberate hazard contact, then completes the course.
- Transition-test checks both scene transitions and fresh state with no duplicate
  inputs. Test assertions accumulate failures and return a nonzero exit code.
- Verified on Godot 4.8 Linux headless; physical controller and Windows export
  have not been independently tested.

Engine reference: [AnimatableBody3D](https://docs.godotengine.org/en/stable/classes/class_animatablebody3d.html).
