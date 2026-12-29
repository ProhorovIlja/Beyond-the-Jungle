extends SceneTree
## On-demand frontend, settings and scene-pause integration checks.

var failed := false

func _initialize() -> void:
	call_deferred("run")

func frames(count: int) -> void:
	for i in count:
		await physics_frame

func ensure(ok: bool, detail: String) -> void:
	if not ok:
		failed = true
		push_error("UI TEST FAILED: " + detail)

func tap(key: Key) -> void:
	var event := InputEventKey.new()
	event.physical_keycode = key
	event.pressed = true
	Input.parse_input_event(event)
	await frames(2)
	event = InputEventKey.new()
	event.physical_keycode = key
	event.pressed = false
	Input.parse_input_event(event)
	await frames(2)

func run() -> void:
	var app = root.get_node("AppState")
	# Do not modify real settings even when invoked with a missing flag.
	if not "--ui-test" in OS.get_cmdline_user_args():
		push_error("Pass -- --ui-test to use isolated test settings")
		quit(1)
		return
	app.restore_defaults()
	change_scene_to_file("res://menu.tscn")
	await frames(8)
	var menu = current_scene
	ensure(menu.course_buttons.size() == 3 and menu.first_button.has_focus(), "menu buttons and focus")
	menu.show_settings()
	await frames(2)
	var panel = menu.settings_panel
	ensure(panel.visible and panel.fullscreen.has_focus(), "settings panel focus")
	panel.deadzone.value = 0.4
	panel.camera_speed.value = 14
	panel.jump_key.select(1)
	panel.jump_key.item_selected.emit(1)
	panel.interact_key.select(1)
	panel.interact_key.item_selected.emit(1)
	panel.vsync.button_pressed = false
	ensure(is_equal_approx(InputMap.action_get_deadzone(&"lab_left"), 0.4), "controller deadzone")
	ensure(app.jump_label() == "J" and app.interact_label() == "F", "key selection")
	ensure(app.camera_response == 14.0 and not app.settings["vsync"], "live setting update")
	app.settings = app.DEFAULTS.duplicate()
	app.load_settings()
	app.apply_settings()
	ensure(app.jump_label() == "J" and app.interact_label() == "F" and app.camera_response == 14.0, "saved settings reload")
	var normalized: Dictionary = app.normalize({"deadzone": 10.0, "camera_response": -20.0, "jump_key": 99, "fullscreen": "bad"})
	ensure(is_equal_approx(normalized["deadzone"], 0.6) and normalized["camera_response"] == 3.0 and normalized["jump_key"] == 0 and not normalized["fullscreen"], "invalid input normalized")
	menu.show_menu()
	menu.course_buttons[1].pressed.emit()
	await frames(24)
	var course = current_scene
	ensure(course.scene_file_path == "res://mechanics.tscn", "course selection")
	ensure("J / A: jump" in course.status.text, "HUD updates binding label")
	var overlay = course.pause_overlay
	await tap(KEY_ESCAPE)
	ensure(paused and overlay.root.visible and overlay.resume_button.has_focus(), "pause hotkey and focus")
	var player_pos: Vector3 = course.player.position
	var shuttle_pos: Vector3 = course.shuttle.position
	Input.action_press(&"lab_right")
	await frames(18)
	Input.action_release(&"lab_right")
	ensure(course.player.position.is_equal_approx(player_pos) and course.shuttle.position.is_equal_approx(shuttle_pos), "pause freezes player and moving platform")
	overlay.show_settings()
	ensure(overlay.settings_panel.visible, "in-game settings")
	overlay.settings_panel.reset()
	ensure(app.jump_label() == "Space" and app.interact_label() == "E", "restore default bindings")
	await tap(KEY_ESCAPE)
	ensure(paused and overlay.menu.visible, "escape backs out of settings")
	await tap(KEY_ESCAPE)
	ensure(not paused and not overlay.root.visible, "resume hotkey")
	ensure("Space / A: jump" in course.status.text, "HUD reflects reset")
	Input.action_press(&"lab_right")
	await frames(15)
	Input.action_release(&"lab_right")
	ensure(course.player.position.x > player_pos.x + 0.3, "physics resumes")
	await tap(KEY_ESCAPE)
	course.falls = 4
	overlay.restart_course()
	await frames(24)
	course = current_scene
	overlay = course.pause_overlay
	ensure(not paused and course.falls == 0 and course.player.position.distance_to(course.course_start) < 1.0, "pause restart")
	await tap(KEY_ESCAPE)
	overlay.leave_course()
	await frames(10)
	ensure(not paused and current_scene.scene_file_path == "res://menu.tscn", "return to menu unpauses")
	ensure(InputMap.action_get_events(&"lab_pause").size() == 2, "no duplicate bindings")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(app.settings_path))
	if failed:
		quit(1)
	else:
		print("TRAVERSAL_UI_TEST_OK")
		quit(0)
