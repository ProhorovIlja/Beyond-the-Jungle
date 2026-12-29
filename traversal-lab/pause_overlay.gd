extends CanvasLayer

const Style = preload("res://menu_style.gd")
const SettingsPanel = preload("res://settings_panel.gd")
var root: Control
var menu: VBoxContainer
var resume_button: Button
var settings_panel: VBoxContainer
var save_message: Label

func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 20
	root = Control.new()
	root.theme = Style.theme()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(root)
	var shade := ColorRect.new()
	shade.color = Color(0.055, 0.09, 0.12, 0.94)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.add_child(shade)
	var box := Style.centered(root, "Paused")
	menu = VBoxContainer.new()
	menu.add_theme_constant_override("separation", 9)
	box.add_child(menu)
	resume_button = Style.button(menu, "Resume", close)
	Style.button(menu, "Restart course", restart_course)
	Style.button(menu, "Save checkpoint", save_checkpoint)
	Style.button(menu, "Settings", show_settings)
	Style.button(menu, "Main menu", leave_course)
	save_message = Label.new()
	save_message.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	menu.add_child(save_message)
	settings_panel = SettingsPanel.new()
	box.add_child(settings_panel)
	settings_panel.back_requested.connect(show_menu)
	settings_panel.hide()
	root.hide()

func _input(event: InputEvent) -> void:
	if event.is_action_pressed(&"lab_pause") and not event.is_echo():
		get_viewport().set_input_as_handled()
		if not root.visible:
			open()
		elif settings_panel.visible:
			show_menu()
		else:
			close()

func open() -> void:
	root.show()
	save_message.text = ""
	show_menu()
	get_tree().paused = true

func close() -> void:
	root.hide()
	get_tree().paused = false
	get_parent().update_hud()

func show_settings() -> void:
	menu.hide()
	settings_panel.show()
	settings_panel.refresh()
	settings_panel.focus_first()

func show_menu() -> void:
	settings_panel.hide()
	menu.show()
	resume_button.grab_focus()

func restart_course() -> void:
	close()
	get_tree().call_deferred("reload_current_scene")

func leave_course() -> void:
	close()
	get_tree().change_scene_to_file("res://menu.tscn")

func save_checkpoint() -> void:
	var state: Dictionary = get_parent().snapshot()
	var error: Error = AppState.save_store.write_slot(state["course"], state)
	save_message.text = "Checkpoint saved" if error == OK else "Save failed — previous save retained"
