extends Control

const Style = preload("res://menu_style.gd")
const SettingsPanel = preload("res://settings_panel.gd")
var menu: VBoxContainer
var settings_panel: VBoxContainer
var first_button: Button
var course_buttons: Array[Button] = []

func _ready() -> void:
	# Preserve existing CLI regression entry points after introducing the menu.
	var args := OS.get_cmdline_user_args()
	if "--self-test" in args or "--route-test" in args:
		call_deferred("start_course", 0)
		return
	theme = Style.theme()
	var background := ColorRect.new()
	background.color = Color("#192734")
	background.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(background)
	var box := Style.centered(self, "TRAVERSAL LAB")
	menu = VBoxContainer.new()
	menu.add_theme_constant_override("separation", 9)
	box.add_child(menu)
	var titles := ["01   Ridge crossing", "02   Shuttle crossing", "03   Switchyard"]
	for i in titles.size():
		course_buttons.append(Style.button(menu, titles[i], start_course.bind(i)))
	first_button = course_buttons[0]
	Style.button(menu, "Settings", show_settings)
	Style.button(menu, "Quit", func(): get_tree().quit())
	settings_panel = SettingsPanel.new()
	box.add_child(settings_panel)
	settings_panel.back_requested.connect(show_menu)
	settings_panel.hide()
	first_button.grab_focus()

func start_course(index: int) -> void:
	if index >= 0 and index < AppState.COURSE_PATHS.size():
		get_tree().change_scene_to_file(AppState.COURSE_PATHS[index])

func show_settings() -> void:
	menu.hide()
	settings_panel.show()
	settings_panel.refresh()
	settings_panel.focus_first()

func show_menu() -> void:
	settings_panel.hide()
	menu.show()
	first_button.grab_focus()
