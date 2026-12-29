extends SceneTree
## Explicit, on-demand smoke test for scene hand-off and fresh run state.

func _initialize() -> void:
	call_deferred("run")

func frames(count: int) -> void:
	for i in count:
		await physics_frame

func run() -> void:
	if change_scene_to_file("res://lab.tscn") != OK:
		quit(1)
		return
	await frames(24)
	for expected in ["res://mechanics.tscn", "res://switchyard.tscn", "res://lab.tscn"]:
		var old = current_scene
		# Satisfy the completion precondition; course completion itself is tested
		# by the separate physics route suites.
		old.finished = true
		Input.action_press(&"lab_next")
		await frames(2)
		Input.action_release(&"lab_next")
		await frames(24)
		var fresh = current_scene
		if fresh == null or fresh.scene_file_path != expected:
			push_error("TRANSITION FAILED: " + expected)
			quit(1)
			return
		if fresh.finished or not fresh.collected.is_empty() or fresh.falls != 0 or fresh.hazard_hits != 0 or not fresh.player.is_on_floor():
			push_error("FRESH STATE FAILED: " + expected)
			quit(1)
			return
		if InputMap.action_get_events(&"lab_next").size() != 2:
			push_error("INPUT BINDINGS DUPLICATED")
			quit(1)
			return
	print("TRAVERSAL_TRANSITIONS_OK")
	quit(0)
