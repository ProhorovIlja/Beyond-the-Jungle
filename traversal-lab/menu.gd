extends Control

const Style = preload("res://menu_style.gd")
const SettingsPanel = preload("res://settings_panel.gd")
var menu: VBoxContainer
var settings_panel: VBoxContainer
var first_button: Button
var course_buttons: Array[Button] = []
var saves_panel: VBoxContainer
var save_buttons: Array[Button] = []
var saves_message: Label
var saves_back: Button
var music_panel: VBoxContainer
var music_service

func _ready() -> void:
	# Preserve existing CLI regression entry points after introducing the menu.
	var args := OS.get_cmdline_user_args()
	if "--self-test" in args or "--route-test" in args:
		call_deferred("start_course", 0)
		return
	if "--mechanics-test" in args:
		call_deferred("start_course", 1)
		return
	if "--switchyard-test" in args or "--switchyard-route-test" in args:
		call_deferred("start_course", 2)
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
	var titles := AppState.COURSE_TITLES
	for i in titles.size():
		course_buttons.append(Style.button(menu, titles[i], start_course.bind(i)))
	first_button = course_buttons[0]
	Style.button(menu, "Load checkpoint", show_saves)
	Style.button(menu, "Settings", show_settings)
	Style.button(menu, "Music player", show_music)
	Style.button(menu, "Quit", func(): get_tree().quit())
	settings_panel = SettingsPanel.new()
	box.add_child(settings_panel)
	settings_panel.back_requested.connect(show_menu)
	settings_panel.hide()
	saves_panel = VBoxContainer.new()
	saves_panel.add_theme_constant_override("separation", 9)
	box.add_child(saves_panel)
	for i in titles.size():
		save_buttons.append(Style.button(saves_panel, titles[i], resume_course.bind(i)))
	saves_message = Label.new()
	saves_panel.add_child(saves_message)
	saves_back = Style.button(saves_panel, "Back", show_menu)
	saves_panel.hide()
	music_service = preload("res://music_player.gd").new()
	if Array(args).any(func(arg): return arg in ["--music-test", "--ui-test", "--save-test"]):
		music_service.music_dir = "user://traversal_music_test"
		music_service.preferences_path = "user://traversal_music_test.cfg"
	elif "--build-smoke" in args:
		music_service.music_dir = "user://traversal_build_smoke_music"
		music_service.preferences_path = "user://traversal_build_smoke_music.cfg"
	add_child(music_service)
	music_panel = preload("res://music_panel.gd").new()
	music_panel.service = music_service
	box.add_child(music_panel)
	music_panel.back_requested.connect(show_menu)
	music_panel.hide()
	first_button.grab_focus()

func start_course(index: int) -> void:
	AppState.load_course(index)

func show_settings() -> void:
	menu.hide()
	music_panel.hide()
	saves_panel.hide()
	settings_panel.show()
	settings_panel.refresh()
	settings_panel.focus_first()

func show_menu() -> void:
	settings_panel.hide()
	saves_panel.hide()
	music_panel.hide()
	menu.show()
	first_button.grab_focus()

func show_saves() -> void:
	menu.hide()
	music_panel.hide()
	settings_panel.hide()
	saves_panel.show()
	saves_message.text = "Select a saved course"
	var focus_target := saves_back
	for i in save_buttons.size():
		var state: Dictionary = AppState.save_store.read_slot(i)
		var btn := save_buttons[i]
		btn.disabled = state.is_empty()
		var summary := "Empty or invalid"
		if not state.is_empty():
			summary = "Complete" if state["finished"] else ("%d/3 tokens · %s" % [state["tokens"].size(), "checkpoint" if state["checkpoint"] else "start"])
			if focus_target == saves_back:
				focus_target = btn
		btn.text = AppState.COURSE_TITLES[i] + " — " + summary
	focus_target.grab_focus()

func resume_course(index: int) -> void:
	if AppState.load_course(index, true) != OK:
		show_saves()
		saves_message.text = "Could not load this checkpoint"

func show_music() -> void:
	menu.hide()
	settings_panel.hide()
	saves_panel.hide()
	music_panel.show()
	music_panel.refresh_library()
	music_panel.focus_first()
