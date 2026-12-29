extends RefCounted
## Original UI styling shared between title and pause screens.

static func theme() -> Theme:
	var t := Theme.new()
	t.default_font_size = 19
	for state in ["normal", "hover", "pressed", "focus"]:
		var box := StyleBoxFlat.new()
		box.bg_color = Color("#283f48") if state == "normal" else Color("#375963")
		box.border_color = Color("#e7bd77") if state == "focus" else Color("#58727a")
		box.set_border_width_all(2 if state == "focus" else 1)
		box.set_corner_radius_all(7)
		box.content_margin_left = 18
		box.content_margin_right = 18
		box.content_margin_top = 8
		box.content_margin_bottom = 8
		if state == "focus":
			box.draw_center = false
		t.set_stylebox(state, "Button", box)
	t.set_color("font_color", "Button", Color("#e4eeef"))
	t.set_color("font_focus_color", "Button", Color("#fff0cf"))
	t.set_color("font_color", "Label", Color("#e4eeef"))
	return t

static func centered(parent: Control, heading: String) -> VBoxContainer:
	var center := CenterContainer.new()
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	parent.add_child(center)
	var box := VBoxContainer.new()
	box.custom_minimum_size.x = 340
	box.add_theme_constant_override("separation", 10)
	center.add_child(box)
	var title := Label.new()
	title.text = heading
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	title.add_theme_font_size_override("font_size", 32)
	box.add_child(title)
	return box

static func button(parent: Control, caption: String, callback: Callable) -> Button:
	var btn := Button.new()
	btn.text = caption
	btn.custom_minimum_size.y = 42
	parent.add_child(btn)
	btn.pressed.connect(callback)
	return btn
