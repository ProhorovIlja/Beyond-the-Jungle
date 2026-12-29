# Traversal Lab

Independent original Godot 4.8 playground for character movement, physics, collision,
checkpoints, moving platforms, interactive interlocks, hazards and course completion. Uses only generated
primitives, not retail data.

For standalone Windows/Linux executables and reproducible packages, see [BUILD.md](BUILD.md).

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
godot --headless --path traversal-lab --script res://save_test.gd -- --save-test
godot --headless --path traversal-lab --script res://music_test.gd -- --music-test
```

- Main menu offers direct access to all three courses, saved checkpoints, Settings
  and the Music player.
- Music player: import locally supplied WAV, OGG Vorbis or MP3 files into
  `user://music`, or place them there manually and select Rescan. Import does
  not overwrite existing names. No soundtrack files are bundled.
- Playback includes previous/next, play/pause, stop, seek, volume, shuffle with
  non-repeating cycles, repeat off/all/one, track list and elapsed/duration display.
  Preferences persist in `user://traversal_music.cfg`. Playback continues on
  other title-menu pages and stops on entering gameplay.
- Escape / controller Back pauses; resume, restart, save checkpoint, settings and main menu are available.
- Save checkpoint explicitly writes a separate slot for the current course.
  Load checkpoint in the main menu lists all three slots. A fresh course does not erase its save.
  Resume returns to the last reached checkpoint (or starting platform), restores pickups,
  puzzle state, falls, hazard hits, elapsed time and completion. Moving hazards/platforms
  restart in their original phase.
- The gameplay timer stops while paused or after completion.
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
- Save-test round-trips all three slots, completed saves, fresh runs, corrupted
  schemas, invalid writes, puzzle collision/visual state, pause timing and slot isolation.
  It uses isolated test files and deletes them after the run.
- Each local save file (`user://traversal_save_0.cfg` through `_2.cfg`) has a versioned
  schema; a temporary file is validated before replacement. Saving is explicit, never scheduled.
- Music-test creates silent WAV fixtures and checks import, name collision, playback,
  pause/resume, seeking, repeat on real track completion, shuffle/history, volume,
  invalid audio, preference reload and title-scene teardown. Optional silent OGG
  and MP3 fixtures via `--codec-test-dir=/path/to/fixtures` exercise both decoders;
  filenames must be `silent.ogg` and `silent.mp3`.
- Verified on Godot 4.8 Linux headless; actual audio output hardware, actual window mode and VSync behavior, physical controller and Windows execution
  have not been independently tested. Native Windows/Linux export, Linux runtime
  and embedded Windows game-data smoke tests are covered by the build tool.

Engine reference: [AnimatableBody3D](https://docs.godotengine.org/en/stable/classes/class_animatablebody3d.html).

Trigger and collision reference: [Area3D](https://docs.godotengine.org/en/stable/classes/class_area3d.html), [CollisionShape3D](https://docs.godotengine.org/en/stable/classes/class_collisionshape3d.html).

Pause and settings references: [Pausing games](https://docs.godotengine.org/en/stable/tutorials/scripting/pausing_games.html), [ConfigFile](https://docs.godotengine.org/en/stable/classes/class_configfile.html).

Save file reference: [DirAccess](https://docs.godotengine.org/en/stable/classes/class_diraccess.html).

Local audio references: [AudioStreamWAV](https://docs.godotengine.org/en/stable/classes/class_audiostreamwav.html), [AudioStreamOggVorbis](https://docs.godotengine.org/en/stable/classes/class_audiostreamoggvorbis.html), [AudioStreamMP3](https://docs.godotengine.org/en/stable/classes/class_audiostreammp3.html).
