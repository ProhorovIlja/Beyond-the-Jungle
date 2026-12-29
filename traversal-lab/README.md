# Traversal Lab

Independent original Godot 4.8 playground for character movement, physics, collision,
checkpoints, moving platforms, interactive interlocks, hazards and course completion. Uses only generated
primitives, not retail data.

Run from repository root:

```sh
godot --path traversal-lab
godot --path traversal-lab res://mechanics.tscn
godot --path traversal-lab res://switchyard.tscn
godot --headless --path traversal-lab -- --self-test
godot --headless --path traversal-lab -- --route-test
godot --headless --path traversal-lab res://mechanics.tscn -- --mechanics-test
godot --headless --path traversal-lab res://switchyard.tscn -- --switchyard-test
godot --headless --path traversal-lab res://switchyard.tscn -- --switchyard-route-test
godot --headless --path traversal-lab --script res://transition_test.gd
godot --headless --path traversal-lab --script res://ui_test.gd -- --ui-test
```

- Main menu offers direct access to all three courses and Settings.
- Escape / controller Back pauses; resume, restart, settings and main menu are available.
- Settings persist in `user://traversal_settings.cfg`: fullscreen, VSync,
  controller deadzone, camera response and alternate Jump (Space/J) and
  Interact (E/F) keys. Restore defaults is available.
- WASD / arrows or left stick: move. Space / gamepad south button: jump.
- R / gamepad north button: respawn; after completion, restart.
- E / gamepad west button: activate nearby switch.
- N / Start after completion: switch to the next course.
- Collect all three tokens and reach the blue exit. The green checkpoint retains
  collected tokens after falling or touching a red hazard.
- Second course: jump aboard the orange shuttle during its near stop, ride until
  its far stop, jump off and navigate around the red hazard.
- Third course: activate the yellow switch to open the solid door, then jump
  over the moving patrol and reach the exit.

Tests:
- Self-test checks collision, jump, triggers, fall recovery, duplicate collection,
  exit locking and restart.
- Route-test traverses the first course with movement and jump inputs only.
- Mechanics-test uses movement input to board, ride and leave the shuttle, verifies
  checkpoint recovery from a deliberate hazard contact, then completes the course.
- Switchyard-test verifies the door physically blocks movement, proximity-gated
  interaction, patrol contact, checkpoint persistence, and full reset.
- Switchyard-route-test traverses the entire third course using only movement,
  interaction and jump inputs.
- Transition-test checks all three scene transitions and fresh state with no duplicate
  inputs. Test assertions accumulate failures and return a nonzero exit code.
- UI-test checks menu navigation, saved settings reload, validation, live
  key mappings and HUD, physics pause/resume, restarting and returning to menu.
  It uses a separate settings file, removed after the test.
- Verified on Godot 4.8 Linux headless; actual window mode and VSync behavior, physical controller and Windows export
  have not been independently tested.

Engine reference: [AnimatableBody3D](https://docs.godotengine.org/en/stable/classes/class_animatablebody3d.html).

Trigger and collision reference: [Area3D](https://docs.godotengine.org/en/stable/classes/class_area3d.html), [CollisionShape3D](https://docs.godotengine.org/en/stable/classes/class_collisionshape3d.html).

Pause and settings references: [Pausing games](https://docs.godotengine.org/en/stable/tutorials/scripting/pausing_games.html), [ConfigFile](https://docs.godotengine.org/en/stable/classes/class_configfile.html).
