extends SceneTree
## On-demand checkpoint roundtrip tests, isolated from real player saves.

var failed := false

func _initialize() -> void:
	call_deferred("run")

func frames(count: int) -> void:
	for i in count:
		await physics_frame

func ensure(ok: bool, detail: String) -> void:
	if not ok:
		failed = true
		push_error("SAVE TEST FAILED: " + detail)

func erase_test_slots(store) -> void:
	for i in 3:
		for suffix in ["", ".tmp"]:
			var path: String = store.path_for(i) + suffix
			if FileAccess.file_exists(path):
				DirAccess.remove_absolute(ProjectSettings.globalize_path(path))

func run() -> void:
	var app = root.get_node("AppState")
	var store = app.save_store
	if not "--save-test" in OS.get_cmdline_user_args() or store.prefix != "user://traversal_test_save_":
		push_error("Pass -- --save-test to use isolated test slots")
		quit(1)
		return
	erase_test_slots(store)
	change_scene_to_file("res://menu.tscn")
	await frames(8)
	var menu = current_scene
	menu.show_saves()
	ensure(menu.save_buttons.all(func(btn): return btn.disabled), "empty slots disabled")
	menu.show_menu()
	menu.course_buttons[0].pressed.emit()
	await frames(24)
	var course = current_scene
	course.player.warp(course.tokens[0].position)
	await frames(12)
	course.pause_overlay.open()
	var time_before: float = course.elapsed_seconds
	await frames(12)
	ensure(is_equal_approx(course.elapsed_seconds, time_before), "timer stops when paused")
	course.pause_overlay.save_checkpoint()
	var first: Dictionary = store.read_slot(0)
	ensure(not first.is_empty() and first.get("tokens") == [0] and not first.get("checkpoint", true), "start save")
	ensure(not FileAccess.file_exists(store.path_for(0) + ".tmp"), "temporary file cleaned")
	course.pause_overlay.leave_course()
	await frames(10)
	menu = current_scene
	menu.show_saves()
	ensure(not menu.save_buttons[0].disabled and menu.save_buttons[1].disabled and menu.save_buttons[2].disabled, "only occupied slot enabled")
	menu.save_buttons[0].pressed.emit()
	await frames(20)
	course = current_scene
	ensure(course.scene_file_path == app.COURSE_PATHS[0] and course.collected.has(0), "first course resumed")
	ensure(course.player.position.distance_to(course.course_start) < 1 and not course.tokens[0].visible, "start and pickup restored")
	course.pause_overlay.open()
	course.pause_overlay.leave_course()
	await frames(10)
	menu = current_scene
	menu.course_buttons[2].pressed.emit()
	await frames(24)
	course = current_scene
	course.player.warp(course.tokens[0].position)
	await frames(10)
	course.player.warp(course.lever.position)
	await frames(5)
	course.interact()
	await frames(5)
	course.player.warp(course.checkpoint_point)
	await frames(10)
	course.player.warp(course.tokens[1].position)
	await frames(8)
	course.player.warp(course.patrol.position + Vector3(0, 0.45, 0))
	await frames(12)
	ensure(course.unlocked and course.collected.size() == 2 and course.falls == 1 and course.hazard_hits == 1, "exercise actual puzzle and hazard")
	course.pause_overlay.open()
	course.pause_overlay.save_checkpoint()
	var third: Dictionary = store.read_slot(2)
	ensure(not third.is_empty() and third.get("switch_open", false) and third.get("checkpoint", false), "puzzle and checkpoint saved")
	ensure(store.read_slot(0) == first, "slots independent")
	# Invalid writes must not replace the good checkpoint.
	var invalid := third.duplicate(true)
	invalid["version"] = 2
	ensure(store.write_slot(2, invalid) == ERR_INVALID_DATA, "reject unsupported version")
	invalid = third.duplicate(true)
	invalid["tokens"] = [0, 0]
	ensure(store.write_slot(2, invalid) == ERR_INVALID_DATA, "reject duplicate tokens")
	invalid["tokens"] = [0, 3]
	ensure(store.write_slot(2, invalid) == ERR_INVALID_DATA, "reject nonexistent token")
	invalid = third.duplicate(true)
	invalid["hazard_hits"] = 10
	ensure(store.write_slot(2, invalid) == ERR_INVALID_DATA, "reject impossible statistics")
	ensure(store.read_slot(2) == third, "prior save retained")
	# Schema-incompatible disk data is not offered for resume.
	var corrupt := ConfigFile.new()
	corrupt.set_value("save", "state", {"version": 999, "course": 1})
	corrupt.save(store.path_for(1))
	ensure(store.read_slot(1).is_empty(), "invalid disk save rejected")
	course.pause_overlay.leave_course()
	await frames(10)
	menu = current_scene
	menu.show_saves()
	ensure(menu.save_buttons[1].disabled and not menu.save_buttons[2].disabled, "invalid and valid disk slots distinguished")
	menu.save_buttons[2].pressed.emit()
	await frames(24)
	course = current_scene
	ensure(course.scene_file_path == app.COURSE_PATHS[2] and app.pending_resume.is_empty(), "resume consumed exactly once")
	ensure(course.unlocked and course.door_shape.disabled and not course.door.visible, "restored door collision and visual")
	ensure(course.respawn == course.checkpoint_point and course.player.position.distance_to(course.checkpoint_point) < 1.0, "restored checkpoint position")
	ensure(course.collected.size() == 2 and not course.tokens[0].visible and not course.tokens[1].visible, "restored pickup visibility")
	ensure(course.falls == 1 and course.hazard_hits == 1 and course.elapsed_seconds >= float(third.get("elapsed_ms", 0)) / 1000.0, "restored statistics")
	# Save again after completing the course; verify atomic replacement.
	course.player.warp(course.tokens[2].position)
	await frames(8)
	course.player.warp(course.gate.position)
	await frames(8)
	ensure(course.finished, "completed resumed course")
	var completed_time: float = course.elapsed_seconds
	await frames(12)
	ensure(is_equal_approx(course.elapsed_seconds, completed_time), "timer stops on completion")
	course.pause_overlay.open()
	course.pause_overlay.save_checkpoint()
	var done: Dictionary = store.read_slot(2)
	ensure(done.get("finished", false) and done.get("tokens", []).size() == 3, "completed save replaces prior slot")
	course.pause_overlay.leave_course()
	await frames(10)
	menu = current_scene
	menu.show_saves()
	menu.save_buttons[2].pressed.emit()
	await frames(12)
	course = current_scene
	ensure(course.finished and course.collected.size() == 3, "completed run restored")
	course.pause_overlay.open()
	course.pause_overlay.leave_course()
	await frames(10)
	menu = current_scene
	menu.course_buttons[2].pressed.emit()
	await frames(24)
	course = current_scene
	ensure(not course.finished and not course.unlocked and course.collected.is_empty() and course.falls == 0, "fresh course does not implicitly load saved state")
	ensure(store.read_slot(2) == done, "fresh run does not erase existing save")
	# The moving-platform course must also persist independently, and overwrite
	# the incompatible slot only after an explicit save.
	course.pause_overlay.open()
	course.pause_overlay.leave_course()
	await frames(10)
	menu = current_scene
	menu.course_buttons[1].pressed.emit()
	await frames(24)
	course = current_scene
	course.player.warp(course.checkpoint_point)
	await frames(10)
	course.player.warp(course.tokens[1].position)
	await frames(10)
	course.pause_overlay.open()
	course.pause_overlay.save_checkpoint()
	var second: Dictionary = store.read_slot(1)
	ensure(second.get("checkpoint", false) and second.get("tokens", []) == [1], "shuttle checkpoint saved")
	course.pause_overlay.leave_course()
	await frames(10)
	menu = current_scene
	menu.show_saves()
	menu.save_buttons[1].pressed.emit()
	await frames(24)
	course = current_scene
	ensure(course.scene_file_path == app.COURSE_PATHS[1] and course.player.position.distance_to(course.checkpoint_point) < 1.0, "shuttle checkpoint resumed")
	ensure(course.collected.has(1) and not course.tokens[1].visible and store.read_slot(0) == first and store.read_slot(2) == done, "all three slots independent")
	erase_test_slots(store)
	if failed:
		quit(1)
	else:
		print("TRAVERSAL_SAVE_TEST_OK")
		quit(0)
