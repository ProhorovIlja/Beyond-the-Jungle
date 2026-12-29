extends VBoxContainer

signal back_requested
var fullscreen: CheckButton
var vsync: CheckButton
var deadzone: HSlider
var camera_speed: HSlider
var jump_key: OptionButton
var interact_key: OptionButton
var message: Label
var refreshing := false

func _ready() -> void:
	add_theme_constant_override("separation", 7)
	fullscreen = toggle("Fullscreen")
	vsync = toggle("Vertical sync")
	deadzone = slider("Controller deadzone", 0.1, 0.6, 0.05)
	camera_speed = slider("Camera response", 3.0, 18.0, 1.0)
	jump_key = option("Jump key", ["Space", "J"])
	interact_key = option("Interact key", ["E", "F"])
	message = Label.new()
	message.add_theme_font_size_override("font_size", 15)
	add_child(message)
	preload("res://menu_style.gd").button(self, "Restore defaults", reset)
	preload("res://menu_style.gd").button(self, "Back", func(): back_requested.emit())
	fullscreen.toggled.connect(func(value): change("fullscreen", value))
	vsync.toggled.connect(func(value): change("vsync", value))
	deadzone.value_changed.connect(func(value): change("deadzone", value))
	camera_speed.value_changed.connect(func(value): change("camera_response", value))
	jump_key.item_selected.connect(func(value): change("jump_key", value))
	interact_key.item_selected.connect(func(value): change("interact_key", value))
	refresh()

func toggle(caption: String) -> CheckButton:
	var control := CheckButton.new()
	control.text = caption
	add_child(control)
	return control

func row(caption: String) -> HBoxContainer:
	var line := HBoxContainer.new()
	add_child(line)
	var label := Label.new()
	label.text = caption
	label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	line.add_child(label)
	return line

func slider(caption: String, lo: float, hi: float, step_size: float) -> HSlider:
	var line := row(caption)
	var control := HSlider.new()
	control.min_value = lo
	control.max_value = hi
	control.step = step_size
	control.custom_minimum_size.x = 130
	control.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	line.add_child(control)
	var value_label := Label.new()
	value_label.custom_minimum_size.x = 48
	line.add_child(value_label)
	control.value_changed.connect(func(value): value_label.text = str(snappedf(value, 0.01)))
	return control

func option(caption: String, items: Array) -> OptionButton:
	var line := row(caption)
	var control := OptionButton.new()
	control.custom_minimum_size.x = 130
	for item in items:
		control.add_item(item)
	line.add_child(control)
	return control

func refresh() -> void:
	refreshing = true
	fullscreen.button_pressed = AppState.settings["fullscreen"]
	vsync.button_pressed = AppState.settings["vsync"]
	deadzone.value = AppState.settings["deadzone"]
	camera_speed.value = AppState.settings["camera_response"]
	jump_key.select(AppState.settings["jump_key"])
	interact_key.select(AppState.settings["interact_key"])
	refreshing = false

func change(name: String, value: Variant) -> void:
	if refreshing:
		return
	var error := AppState.update_settings({name: value})
	message.text = "Saved" if error == OK else "Applied, but saving failed"

func reset() -> void:
	var error := AppState.restore_defaults()
	refresh()
	message.text = "Defaults restored" if error == OK else "Defaults applied, but saving failed"

func focus_first() -> void:
	fullscreen.grab_focus()
