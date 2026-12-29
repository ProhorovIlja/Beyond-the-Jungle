extends Node
## Persistent settings, validated before applying to the engine.

const DEFAULTS := {"fullscreen": false, "vsync": true, "deadzone": 0.2,
	"camera_response": 8.0, "jump_key": 0, "interact_key": 0}
const COURSE_TITLES := ["Ridge crossing", "Shuttle crossing", "Switchyard"]
const COURSE_PATHS := ["res://lab.tscn", "res://mechanics.tscn", "res://switchyard.tscn"]
var settings: Dictionary = DEFAULTS.duplicate()
var settings_path := "user://traversal_settings.cfg"
var camera_response := 8.0
var save_store = preload("res://save_store.gd").new()
var pending_resume: Dictionary = {}

func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	if "--ui-test" in args or "--save-test" in args or "--music-test" in args:
		save_store.prefix = "user://traversal_test_save_"
		settings_path = "user://traversal_settings-test.cfg"
		if "--ui-test" in args:
			load_settings()
	elif "--build-smoke" in args or "--build-tool" in args:
		save_store.prefix = "user://traversal_build_smoke_save_"
		settings_path = "user://traversal_build_smoke_settings.cfg"
	elif not Array(args).any(func(arg): return arg in ["--self-test", "--route-test", "--mechanics-test", "--switchyard-test", "--switchyard-route-test"]):
		load_settings()
	apply_settings()

func normalize(raw: Dictionary) -> Dictionary:
	var result := DEFAULTS.duplicate()
	for name in ["fullscreen", "vsync"]:
		if typeof(raw.get(name)) == TYPE_BOOL:
			result[name] = raw[name]
	for name in ["deadzone", "camera_response"]:
		var value: Variant = raw.get(name)
		if typeof(value) in [TYPE_FLOAT, TYPE_INT] and is_finite(float(value)):
			result[name] = clampf(float(value), 0.1 if name == "deadzone" else 3.0,
				0.6 if name == "deadzone" else 18.0)
	for name in ["jump_key", "interact_key"]:
		var value: Variant = raw.get(name)
		if typeof(value) == TYPE_INT and value in [0, 1]:
			result[name] = value
	return result

func load_settings() -> void:
	var cfg := ConfigFile.new()
	var raw := {}
	if cfg.load(settings_path) == OK:
		for name in DEFAULTS:
			raw[name] = cfg.get_value("settings", name, DEFAULTS[name])
	settings = normalize(raw)

func update_settings(changes: Dictionary) -> Error:
	var merged := settings.duplicate()
	merged.merge(changes, true)
	settings = normalize(merged)
	apply_settings()
	return save_settings()

func restore_defaults() -> Error:
	settings = DEFAULTS.duplicate()
	apply_settings()
	return save_settings()

func save_settings() -> Error:
	var cfg := ConfigFile.new()
	for name in settings:
		cfg.set_value("settings", name, settings[name])
	return cfg.save(settings_path)

func apply_settings() -> void:
	camera_response = settings["camera_response"]
	if DisplayServer.get_name() != "headless":
		var mode := DisplayServer.WINDOW_MODE_FULLSCREEN if settings["fullscreen"] else DisplayServer.WINDOW_MODE_WINDOWED
		var vsync_mode := DisplayServer.VSYNC_ENABLED if settings["vsync"] else DisplayServer.VSYNC_DISABLED
		if DisplayServer.window_get_mode() != mode:
			DisplayServer.window_set_mode(mode)
		if DisplayServer.window_get_vsync_mode() != vsync_mode:
			DisplayServer.window_set_vsync_mode(vsync_mode)
	install_input()

func jump_label() -> String:
	return "Space" if settings["jump_key"] == 0 else "J"

func interact_label() -> String:
	return "E" if settings["interact_key"] == 0 else "F"

func bind_key(action: StringName, key: Key) -> void:
	var event := InputEventKey.new()
	event.physical_keycode = key
	InputMap.action_add_event(action, event)

func install_input() -> void:
	for name in [&"lab_left", &"lab_right", &"lab_forward", &"lab_back", &"lab_jump", &"lab_retry", &"lab_next", &"lab_interact", &"lab_pause"]:
		if InputMap.has_action(name):
			InputMap.action_erase_events(name)
		else:
			InputMap.add_action(name)
		InputMap.action_set_deadzone(name, settings["deadzone"])
	for spec in [[&"lab_left", KEY_A], [&"lab_right", KEY_D], [&"lab_forward", KEY_W], [&"lab_back", KEY_S],
			[&"lab_left", KEY_LEFT], [&"lab_right", KEY_RIGHT], [&"lab_forward", KEY_UP], [&"lab_back", KEY_DOWN],
			[&"lab_jump", KEY_SPACE if settings["jump_key"] == 0 else KEY_J], [&"lab_retry", KEY_R],
			[&"lab_next", KEY_N], [&"lab_interact", KEY_E if settings["interact_key"] == 0 else KEY_F], [&"lab_pause", KEY_ESCAPE]]:
		bind_key(spec[0], spec[1])
	for spec in [[&"lab_left", JOY_AXIS_LEFT_X, -1.0], [&"lab_right", JOY_AXIS_LEFT_X, 1.0],
			[&"lab_forward", JOY_AXIS_LEFT_Y, -1.0], [&"lab_back", JOY_AXIS_LEFT_Y, 1.0]]:
		var event := InputEventJoypadMotion.new()
		event.axis = spec[1]
		event.axis_value = spec[2]
		InputMap.action_add_event(spec[0], event)
	for spec in [[&"lab_jump", JOY_BUTTON_A], [&"lab_retry", JOY_BUTTON_Y], [&"lab_next", JOY_BUTTON_START],
			[&"lab_interact", JOY_BUTTON_X], [&"lab_pause", JOY_BUTTON_BACK]]:
		var event := InputEventJoypadButton.new()
		event.button_index = spec[1]
		InputMap.action_add_event(spec[0], event)

func load_course(index: int, saved: bool = false) -> Error:
	if index < 0 or index >= COURSE_PATHS.size():
		return ERR_INVALID_PARAMETER
	pending_resume.clear()
	if saved:
		pending_resume = save_store.read_slot(index)
		if pending_resume.is_empty():
			return ERR_FILE_CORRUPT
	var error := get_tree().change_scene_to_file(COURSE_PATHS[index])
	if error != OK:
		pending_resume.clear()
	return error

func consume_resume(path: String) -> Dictionary:
	var state := pending_resume.duplicate(true)
	pending_resume.clear()
	var index := COURSE_PATHS.find(path)
	return state if save_store.valid(state, index) else {}
